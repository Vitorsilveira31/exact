//! Streamable HTTP for local clients that the app does not start (LLP 1213.002).
//!
//! Any page in a browser and any account on the machine can reach a loopback port. A
//! request must name the listener in `Host`, come from no other origin and carry the
//! app's token before the listener reads its body or runs any of the app's code.
use crate::local::{ready, transient, CONSENT_TIMEOUT};
use crate::{
    jsonrpc_error, parse_rpc_frame, ClientInfo, McpSession, OperationHost, RpcFrame,
    MAX_FRAME_BYTES, MCP_PROTOCOL_VERSION,
};
use rustix::event::{poll, PollFd, PollFlags};
use rustix::net::{self, sockopt, AddressFamily, SocketType};
use serde_json::Value;
use std::io::{self, ErrorKind, Read, Write};
use std::net::{Ipv4Addr, Ipv6Addr, Shutdown, SocketAddrV6, TcpListener, TcpStream};
use std::os::unix::net::UnixStream;
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};
use std::thread::{self, JoinHandle};
use std::time::{Duration, Instant};

const PATH: &str = "/mcp";
const MIN_TOKEN_BYTES: usize = 32;
const MAX_HEAD_BYTES: usize = 16_384;
const MAX_HEADERS: usize = 64;
/// Connections that have not shown the token. The oldest one gives way to the next.
const MAX_WAITING: usize = 32;
/// Requests with the token that are being answered.
const MAX_ACTIVE: usize = 16;
/// Connections that have a thread: the ones above, and those that gave way and are closing.
const MAX_THREADS: usize = 64;
/// Open sessions. The least recently used one gives way to the next.
const MAX_SESSIONS: usize = 16;
/// The largest limit that an app can set for one message.
const MAX_MESSAGE_BYTES: usize = 64 << 20;
/// The time to send a whole request, and again to read a whole reply.
const TRANSFER_TIMEOUT: Duration = Duration::from_secs(10);
/// The time to let a refused client finish sending, so that it can read the refusal.
const LINGER: Duration = Duration::from_secs(2);

/// A Streamable HTTP listener on 127.0.0.1, and on ::1 where it is free, for several
/// clients at once.
/// Drop on the store worker to close it and end every session.
pub struct LocalMcpHttp {
    url: String,
    stop: UnixStream,
    worker: Option<JoinHandle<()>>,
}

impl LocalMcpHttp {
    /// `app_json` is the text of the app's manifest. Its `host.macos.mcpHttp` line grants
    /// the listener and names its URL.
    ///
    /// Every client sends `token` as `Authorization: Bearer <token>`. Make one with
    /// [`Self::new_token`], and show it or store it where other accounts cannot read it.
    ///
    /// `authorize` runs once for each client that initializes, one at a time, with the
    /// same rules as [`crate::LocalMcp::bind`]. Its `cancelled(wait)` wakes for a client
    /// that resets its connection. One that only closes may still read the answer.
    ///
    /// [`Self::options`] also shows which client asks and takes larger messages.
    pub fn bind<H: OperationHost + Send + 'static>(
        app_json: &str,
        token: &str,
        mut authorize: impl FnMut(&dyn Fn(Duration) -> bool) -> Option<McpSession<H>> + Send + 'static,
    ) -> io::Result<Self> {
        Self::options(app_json, token).bind(move |_, cancelled| authorize(cancelled))
    }

    /// The choices that [`Self::bind`] leaves at their defaults.
    pub fn options<'a>(app_json: &'a str, token: &'a str) -> LocalMcpHttpOptions<'a> {
        LocalMcpHttpOptions {
            app_json,
            token,
            max_message_bytes: MAX_FRAME_BYTES,
        }
    }

    /// A new 256-bit token.
    pub fn new_token() -> io::Result<String> {
        random_hex::<32>()
    }

    /// The URL to give to clients with the token. It names 127.0.0.1 instead of
    /// `localhost` when the listener could not take ::1.
    pub fn url(&self) -> &str {
        &self.url
    }
}

/// The choices for a [`LocalMcpHttp`] listener.
pub struct LocalMcpHttpOptions<'a> {
    app_json: &'a str,
    token: &'a str,
    max_message_bytes: usize,
}

impl LocalMcpHttpOptions<'_> {
    /// Take messages of up to `bytes`, from 65,536, the default, to 67,108,864. The app holds up to
    /// 16 at once, so set what its largest operation needs.
    pub fn max_message_bytes(mut self, bytes: usize) -> Self {
        self.max_message_bytes = bytes;
        self
    }

    /// Open the listener as [`LocalMcpHttp::bind`] does. `authorize` also receives what the client
    /// says about itself.
    pub fn bind<H: OperationHost + Send + 'static>(
        self,
        authorize: impl FnMut(&ClientInfo, &dyn Fn(Duration) -> bool) -> Option<McpSession<H>>
            + Send
            + 'static,
    ) -> io::Result<LocalMcpHttp> {
        let Self {
            app_json,
            token,
            max_message_bytes,
        } = self;
        let invalid = |why: &str| io::Error::new(ErrorKind::InvalidInput, why);
        if !(MAX_FRAME_BYTES..=MAX_MESSAGE_BYTES).contains(&max_message_bytes) {
            return Err(invalid("set max_message_bytes from 65536 to 67108864"));
        }
        let manifest: Value = serde_json::from_str(app_json)?;
        let url = manifest
            .pointer("/host/macos/mcpHttp")
            .and_then(Value::as_str)
            .ok_or_else(|| {
                io::Error::new(
                    ErrorKind::PermissionDenied,
                    "add host.macos.mcpHttp to app.json with the listener's URL, such as http://localhost:7391/mcp",
                )
            })?;
        let port = url
            .strip_prefix("http://localhost:")
            .and_then(|rest| rest.strip_suffix(PATH))
            .and_then(|port| port.parse::<u16>().ok().filter(|n| n.to_string() == port))
            .filter(|port| *port >= 1024)
            .ok_or_else(|| {
                invalid("write host.macos.mcpHttp as http://localhost:<port>/mcp with a port from 1024 to 65535")
            })?;
        let allowed = |b: u8| b.is_ascii_alphanumeric() || b"-._~+/=".contains(&b);
        if token.len() < MIN_TOKEN_BYTES || !token.bytes().all(allowed) {
            return Err(invalid(
                "make the token with LocalMcpHttp::new_token and keep it",
            ));
        }
        let listeners = listen(port)?;
        // Another program may hold the ::1 that `localhost` can mean.
        let url = match listeners.len() {
            2 => url.to_owned(),
            _ => format!("http://127.0.0.1:{port}{PATH}"),
        };
        let (stop, cancel) = UnixStream::pair()?;
        let server = Server {
            hosts: ["localhost", "127.0.0.1", "[::1]"].map(|host| format!("{host}:{port}")),
            token: token.to_owned(),
            max_message_bytes,
            authorize: Mutex::new(authorize),
            sessions: Mutex::default(),
            peers: Mutex::default(),
            cancel,
        };
        let worker = thread::Builder::new()
            .name("exact-mcp-http".into())
            .spawn(move || server.run(&listeners))?;
        Ok(LocalMcpHttp {
            url,
            stop,
            worker: Some(worker),
        })
    }
}

impl Drop for LocalMcpHttp {
    fn drop(&mut self) {
        let _ = self.stop.shutdown(Shutdown::Both);
        if let Some(worker) = self.worker.take() {
            let _ = worker.join();
        }
    }
}

/// Take the port on 127.0.0.1, and on ::1 unless the machine has none or another program
/// holds the port there.
fn listen(port: u16) -> io::Result<Vec<TcpListener>> {
    let four = TcpListener::bind((Ipv4Addr::LOCALHOST, port)).map_err(|e| match e.kind() {
        ErrorKind::AddrInUse => io::Error::new(
            ErrorKind::AddrInUse,
            format!("port {port} is in use. Reuse the open LocalMcpHttp handle, or choose another port in host.macos.mcpHttp"),
        ),
        _ => e,
    })?;
    let mut listeners = vec![four];
    listeners.extend(listen_v6(port));
    for listener in &listeners {
        listener.set_nonblocking(true)?;
    }
    Ok(listeners)
}

fn listen_v6(port: u16) -> io::Result<TcpListener> {
    let fd = net::socket(AddressFamily::INET6, SocketType::STREAM, None)?;
    rustix::io::ioctl_fioclex(&fd)?;
    sockopt::set_ipv6_v6only(&fd, true)?;
    sockopt::set_socket_reuseaddr(&fd, true)?;
    net::bind(&fd, &SocketAddrV6::new(Ipv6Addr::LOCALHOST, port, 0, 0))?;
    net::listen(&fd, 128)?;
    Ok(fd.into())
}

fn random_hex<const N: usize>() -> io::Result<String> {
    let mut bytes = [0; N];
    getrandom::fill(&mut bytes).map_err(|e| io::Error::other(e.to_string()))?;
    Ok(bytes.iter().map(|b| format!("{b:02x}")).collect())
}

fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

type SharedSession<H> = Arc<Mutex<McpSession<H>>>;

struct Server<H, F> {
    /// The values of `Host` that name this listener.
    hosts: [String; 3],
    token: String,
    max_message_bytes: usize,
    authorize: Mutex<F>,
    /// In order of use, the latest last.
    sessions: Mutex<Vec<(String, SharedSession<H>)>>,
    peers: Mutex<Peers>,
    cancel: UnixStream,
}

#[derive(Default)]
struct Peers {
    /// In order of arrival.
    waiting: Vec<Arc<TcpStream>>,
    active: usize,
    threads: usize,
}

/// One connection's place in [`Peers`].
struct Place<'a> {
    peers: &'a Mutex<Peers>,
    stream: Arc<TcpStream>,
    active: bool,
}

impl<'a> Place<'a> {
    /// Take a place, or refuse the connection here when every thread is taken.
    fn new(peers: &'a Mutex<Peers>, stream: TcpStream) -> Option<Self> {
        let mut held = lock(peers);
        if held.threads == MAX_THREADS {
            // The new socket's empty buffer takes the whole reply without a wait.
            let _ = stream.set_nonblocking(true);
            let _ = (&stream).write(&busy().bytes());
            return None;
        }
        held.threads += 1;
        let stream = Arc::new(stream);
        if held.waiting.len() == MAX_WAITING {
            let _ = held.waiting.remove(0).shutdown(Shutdown::Both);
        }
        held.waiting.push(stream.clone());
        Some(Self {
            peers,
            stream,
            active: false,
        })
    }

    fn activate(&mut self) -> Result<(), Reply> {
        let mut held = lock(self.peers);
        if held.active == MAX_ACTIVE {
            return Err(busy());
        }
        let at = held
            .waiting
            .iter()
            .position(|peer| Arc::ptr_eq(peer, &self.stream));
        // A connection that gave way cannot read a reply, so it must not start a call.
        held.waiting
            .remove(at.ok_or_else(|| Reply::from(io::Error::from(ErrorKind::ConnectionAborted)))?);
        held.active += 1;
        self.active = true;
        Ok(())
    }
}

impl Drop for Place<'_> {
    fn drop(&mut self) {
        let mut held = lock(self.peers);
        held.threads -= 1;
        if self.active {
            held.active -= 1;
        } else {
            held.waiting.retain(|peer| !Arc::ptr_eq(peer, &self.stream));
        }
    }
}

/// A connection with one deadline for the whole transfer. Partial progress does not extend it.
struct Peer<'a> {
    stream: &'a TcpStream,
    cancel: &'a UnixStream,
    end: Instant,
}

impl Peer<'_> {
    fn transfer(
        &self,
        events: PollFlags,
        mut action: impl FnMut(&TcpStream) -> io::Result<usize>,
    ) -> io::Result<usize> {
        loop {
            if Instant::now() >= self.end {
                return Err(ErrorKind::TimedOut.into());
            }
            ready(self.stream, events, self.cancel, Some(self.end))?;
            match action(self.stream) {
                Err(e) if e.kind() == ErrorKind::WouldBlock => continue,
                result => return result,
            }
        }
    }
}

impl Read for Peer<'_> {
    fn read(&mut self, buf: &mut [u8]) -> io::Result<usize> {
        self.transfer(PollFlags::IN, |mut stream| stream.read(buf))
    }
}

impl Write for Peer<'_> {
    fn write(&mut self, buf: &[u8]) -> io::Result<usize> {
        self.transfer(PollFlags::OUT, |mut stream| stream.write(buf))
    }

    fn flush(&mut self) -> io::Result<()> {
        Ok(())
    }
}

struct Reply {
    status: &'static str,
    /// Further header lines, each with its line ending.
    headers: String,
    body: String,
}

impl Reply {
    fn new(status: &'static str, why: &str) -> Self {
        Self::json(status, jsonrpc_error(Value::Null, -32600, why))
    }

    fn json(status: &'static str, body: String) -> Self {
        Self {
            status,
            headers: String::new(),
            body,
        }
    }

    fn header(mut self, name: &str, value: &str) -> Self {
        self.headers.push_str(&format!("{name}: {value}\r\n"));
        self
    }

    fn bytes(&self) -> Vec<u8> {
        let Self {
            status,
            headers,
            body,
        } = self;
        let kind = if body.is_empty() {
            ""
        } else {
            "Content-Type: application/json\r\n"
        };
        // RFC 9110 §8.6 forbids a length on 204.
        let length = if *status == "204 No Content" {
            String::new()
        } else {
            format!("Content-Length: {}\r\n", body.len())
        };
        let head = format!(
            "HTTP/1.1 {status}\r\n{kind}{length}{headers}Cache-Control: no-store\r\nConnection: close\r\n\r\n"
        );
        (head + body).into_bytes()
    }
}

fn busy() -> Reply {
    Reply::new("503 Service Unavailable", "Too many calls are open.")
}

impl From<io::Error> for Reply {
    fn from(error: io::Error) -> Self {
        match error.kind() {
            ErrorKind::TimedOut => Self::new("408 Request Timeout", "Send the whole request."),
            _ => Self::new("400 Bad Request", "The request ended early."),
        }
    }
}

/// Read up to the empty line that ends the header. The rest starts the body.
fn read_head(peer: &mut Peer<'_>) -> Result<(Vec<u8>, usize), Reply> {
    let mut buf = Vec::new();
    let mut chunk = [0; 4096];
    loop {
        let count = peer.read(&mut chunk)?;
        if count == 0 {
            return Err(io::Error::from(ErrorKind::UnexpectedEof).into());
        }
        let from = buf.len().saturating_sub(3);
        buf.extend_from_slice(&chunk[..count]);
        let end = buf[from..].windows(4).position(|w| w == b"\r\n\r\n");
        let end = end.map(|at| from + at + 4);
        if end.unwrap_or(buf.len()) > MAX_HEAD_BYTES {
            return Err(Reply::new(
                "431 Request Header Fields Too Large",
                "Send at most 16384 bytes of headers.",
            ));
        }
        if let Some(end) = end {
            return Ok((buf, end));
        }
    }
}

struct Head<'a> {
    method: &'a str,
    path: &'a str,
    headers: &'a [httparse::Header<'a>],
}

impl<'a> Head<'a> {
    /// The one value of a header. Two values could each satisfy a different check.
    fn get(&self, name: &str) -> Result<Option<&'a str>, Reply> {
        let mut values = self
            .headers
            .iter()
            .filter(|h| h.name.eq_ignore_ascii_case(name));
        let Some(first) = values.next() else {
            return Ok(None);
        };
        match std::str::from_utf8(first.value) {
            Ok(value) if values.next().is_none() => Ok(Some(value)),
            _ => Err(Reply::new(
                "400 Bad Request",
                &format!("Send one valid {name} header."),
            )),
        }
    }

    fn body_len(&self, max: usize) -> Result<usize, Reply> {
        let length = self.get("Content-Length")?;
        if self.get("Transfer-Encoding")?.is_some() || length.is_none() {
            return Err(Reply::new(
                "411 Length Required",
                "Send Content-Length without a transfer coding.",
            ));
        }
        let digits = length.filter(|l| !l.is_empty() && l.bytes().all(|b| b.is_ascii_digit()));
        let digits = digits
            .ok_or_else(|| Reply::new("400 Bad Request", "Write Content-Length in digits."))?;
        // Digits that overflow are a length over the limit too.
        digits
            .parse()
            .ok()
            .filter(|len| *len <= max)
            .ok_or_else(|| {
                Reply::new(
                    "413 Content Too Large",
                    &format!("Send at most {max} bytes."),
                )
            })
    }
}

/// Compare without a branch on the first difference, which would time the token.
fn same(a: &[u8], b: &[u8]) -> bool {
    a.len() == b.len()
        && a.iter()
            .zip(b)
            .fold(0, |seen, (x, y)| std::hint::black_box(seen | (x ^ y)))
            == 0
}

impl<H, F> Server<H, F>
where
    H: OperationHost + Send,
    F: FnMut(&ClientInfo, &dyn Fn(Duration) -> bool) -> Option<McpSession<H>> + Send,
{
    fn run(&self, listeners: &[TcpListener]) {
        // The scope joins every connection. Each one watches `cancel` while it waits.
        thread::scope(|scope| loop {
            let mut fds: Vec<_> = listeners
                .iter()
                .map(|l| PollFd::new(l, PollFlags::IN))
                .chain([PollFd::new(&self.cancel, PollFlags::IN)])
                .collect();
            let polled = rustix::io::retry_on_intr(|| poll(&mut fds, None));
            if polled.is_err() || !fds[listeners.len()].revents().is_empty() {
                return;
            }
            for listener in listeners {
                // The bound lets a steady stream of callers neither hold off the other
                // address nor hide `cancel`.
                for _ in 0..MAX_THREADS {
                    let stream = match listener.accept() {
                        Ok((stream, _)) => stream,
                        Err(e) if e.kind() == ErrorKind::WouldBlock => break,
                        Err(e) if transient(e.kind()) => continue,
                        Err(e) => {
                            // The process may be out of descriptors. Try again, but not at once.
                            eprintln!("exact-mcp: accept failed: {e}");
                            let until = Some(Instant::now() + Duration::from_secs(1));
                            let _ = ready(&self.cancel, PollFlags::IN, &self.cancel, until);
                            break;
                        }
                    };
                    if let Some(place) = Place::new(&self.peers, stream) {
                        // Without a thread to answer it, the connection closes.
                        let _ = thread::Builder::new()
                            .name("exact-mcp-call".into())
                            .spawn_scoped(scope, move || self.serve(place));
                    }
                }
            }
        });
    }

    fn serve(&self, mut place: Place<'_>) {
        let stream = place.stream.clone();
        if stream.set_nonblocking(true).is_err() {
            return;
        }
        let mut peer = Peer {
            stream: &stream,
            cancel: &self.cancel,
            end: Instant::now() + TRANSFER_TIMEOUT,
        };
        let reply = self.answer(&mut place, &mut peer);
        let refused = reply.is_err();
        let reply = reply.unwrap_or_else(|reply| reply);
        peer.end = Instant::now() + TRANSFER_TIMEOUT;
        if peer.write_all(&reply.bytes()).is_err() || !refused {
            return;
        }
        // Closing with unread input resets the connection and can discard the refusal.
        let _ = stream.shutdown(Shutdown::Write);
        peer.end = Instant::now() + LINGER;
        let _ = io::copy(&mut peer, &mut io::sink());
    }

    fn answer(&self, place: &mut Place<'_>, peer: &mut Peer<'_>) -> Result<Reply, Reply> {
        let (buf, end) = read_head(peer)?;
        let mut headers = [httparse::EMPTY_HEADER; MAX_HEADERS];
        let mut request = httparse::Request::new(&mut headers);
        let parsed = request.parse(&buf[..end]);
        let (Ok(httparse::Status::Complete(len)), Some(method), Some(path)) =
            (parsed, request.method, request.path)
        else {
            return Err(Reply::new("400 Bad Request", "Send an HTTP/1.1 request."));
        };
        // The parser also ends the header at two bare line feeds.
        if len != end {
            return Err(Reply::new("400 Bad Request", "End header lines with CRLF."));
        }
        let head = Head {
            method,
            path,
            headers: request.headers,
        };
        self.admit(&head)?;
        place.activate()?;
        if head.path != PATH {
            return Err(Reply::new("404 Not Found", "The endpoint is /mcp."));
        }
        match head.method {
            "POST" => self.post(&head, &buf[end..], peer),
            "DELETE" => {
                let (id, _) = self.session(&head)?;
                lock(&self.sessions).retain(|(open, _)| open != id);
                Ok(Reply::json("204 No Content", String::new()))
            }
            // The listener sends nothing that no request asked for.
            _ => Err(Reply::new("405 Method Not Allowed", "Use POST or DELETE.")
                .header("Allow", "POST, DELETE")),
        }
    }

    /// Decide from the header alone whether the caller may use the listener.
    fn admit(&self, head: &Head<'_>) -> Result<(), Reply> {
        let known = |authority: &str| self.hosts.iter().any(|h| h.eq_ignore_ascii_case(authority));
        // A page can point a name of its own at 127.0.0.1. `Host` still has that name.
        if !head.get("Host")?.is_some_and(known) {
            return Err(Reply::new(
                "403 Forbidden",
                "Host must name this listener. Use the URL that the app shows.",
            ));
        }
        // A browser adds `Origin` to every POST, and a page cannot change it.
        let origin = head.get("Origin")?;
        if origin.is_some_and(|o| !o.strip_prefix("http://").is_some_and(known)) {
            return Err(Reply::new(
                "403 Forbidden",
                "A page of another origin cannot use this listener.",
            ));
        }
        let token = head
            .get("Authorization")?
            .and_then(|value| value.split_once(' '))
            .filter(|(scheme, _)| scheme.eq_ignore_ascii_case("Bearer"));
        if !token.is_some_and(|(_, token)| same(token.as_bytes(), self.token.as_bytes())) {
            return Err(Reply::new(
                "401 Unauthorized",
                "Send the app's token as Authorization: Bearer <token>.",
            )
            .header("WWW-Authenticate", "Bearer"));
        }
        Ok(())
    }

    fn post(&self, head: &Head<'_>, start: &[u8], peer: &mut Peer<'_>) -> Result<Reply, Reply> {
        let media = head.get("Content-Type")?.and_then(|t| t.split(';').next());
        if !media.is_some_and(|t| t.trim().eq_ignore_ascii_case("application/json")) {
            return Err(Reply::new(
                "415 Unsupported Media Type",
                "Send Content-Type: application/json.",
            ));
        }
        let len = head.body_len(self.max_message_bytes)?;
        let expect = head.get("Expect")?;
        if expect.is_some_and(|e| e.eq_ignore_ascii_case("100-continue")) {
            peer.write_all(b"HTTP/1.1 100 Continue\r\n\r\n")?;
        }
        let mut body = start[..start.len().min(len)].to_vec();
        // The memory grows with the bytes that arrive, not with the length that the client claims.
        let rest = len - body.len();
        let arrived = Read::take(&mut *peer, rest as u64).read_to_end(&mut body)?;
        if arrived < rest {
            return Err(io::Error::from(ErrorKind::UnexpectedEof).into());
        }
        let text = std::str::from_utf8(&body)
            .map_err(|_| Reply::new("400 Bad Request", "Send the message in UTF-8."))?;
        match parse_rpc_frame(text, self.max_message_bytes) {
            RpcFrame::Reply(error) => Err(Reply::json("400 Bad Request", error)),
            RpcFrame::Request(id, method, params) if method == "initialize" => {
                self.initialize(id, &params, peer)
            }
            RpcFrame::Request(id, method, params) => {
                let (_, session) = self.session(head)?;
                let mut session = session.lock().map_err(|_| ended())?;
                let reply = session.handle_request(id, &method, &params);
                Ok(Reply::json("200 OK", reply))
            }
            RpcFrame::Ignore => {
                self.session(head)?;
                Ok(Reply::json("202 Accepted", String::new()))
            }
        }
    }

    fn initialize(&self, id: Value, params: &Value, peer: &Peer<'_>) -> Result<Reply, Reply> {
        let client = ClientInfo::of(params);
        let session = {
            let mut authorize = lock(&self.authorize);
            let end = Instant::now() + CONSENT_TIMEOUT;
            let cancelled = |wait| cancelled(peer.stream, &self.cancel, end, wait);
            // The client may have left while another one was waiting for consent.
            (!cancelled(Duration::ZERO)).then(|| authorize(&client, &cancelled))
        };
        let mut session = session
            .flatten()
            .ok_or_else(|| Reply::new("403 Forbidden", "The app did not accept this client."))?;
        let body = session.handle_request(id, "initialize", params);
        let name = random_hex::<16>()
            .map_err(|_| Reply::new("500 Internal Server Error", "Initialize again."))?;
        let reply = Reply::json("200 OK", body).header("Mcp-Session-Id", &name);
        let mut sessions = lock(&self.sessions);
        if sessions.len() == MAX_SESSIONS {
            sessions.remove(0);
        }
        sessions.push((name, Arc::new(Mutex::new(session))));
        Ok(reply)
    }

    /// Find the session that a request names and make it the latest used.
    fn session<'h>(&self, head: &Head<'h>) -> Result<(&'h str, SharedSession<H>), Reply> {
        let id = head.get("Mcp-Session-Id")?.ok_or_else(|| {
            Reply::new(
                "400 Bad Request",
                "Initialize first and send Mcp-Session-Id.",
            )
        })?;
        let version = head.get("MCP-Protocol-Version")?;
        if version.is_some_and(|v| v != MCP_PROTOCOL_VERSION) {
            return Err(Reply::new(
                "400 Bad Request",
                &format!("This session uses MCP {MCP_PROTOCOL_VERSION}."),
            ));
        }
        let mut sessions = lock(&self.sessions);
        let at = sessions.iter().position(|(open, _)| open == id);
        let entry = sessions.remove(at.ok_or_else(ended)?);
        let session = entry.1.clone();
        sessions.push(entry);
        Ok((id, session))
    }
}

/// Wait for the end of a client's consent. A client may close its sending side and still
/// read the answer, so only a connection that is gone in both directions ends it.
fn cancelled(stream: &TcpStream, cancel: &UnixStream, end: Instant, wait: Duration) -> bool {
    let now = Instant::now();
    let until = now + wait.min(end.saturating_duration_since(now));
    let mut events = PollFlags::IN;
    loop {
        match ready(stream, events, cancel, Some(until)) {
            // The end of the client's input stays readable. Stop asking for it. Linux
            // still reports a reset then, and macOS shows it to the next call.
            Ok(()) if stream.peer_addr().is_ok() => events = PollFlags::empty(),
            Err(e) if e.kind() == ErrorKind::TimedOut => return Instant::now() >= end,
            _ => return true,
        }
    }
}

/// A client starts a new session when it sees this status.
fn ended() -> Reply {
    Reply::new(
        "404 Not Found",
        "The session has ended. Initialize a new one.",
    )
}

#[test]
fn seeded_partial_progress_does_not_extend_a_request() {
    let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
    let mut client = TcpStream::connect(listener.local_addr().unwrap()).unwrap();
    let (stream, _) = listener.accept().unwrap();
    stream.set_nonblocking(true).unwrap();
    let (_stop, cancel) = UnixStream::pair().unwrap();
    let mut peer = Peer {
        stream: &stream,
        cancel: &cancel,
        end: Instant::now() + Duration::from_millis(60),
    };
    // Bytes keep arriving well past the deadline, and then the client leaves.
    let drip = thread::spawn(move || {
        for _ in 0..100 {
            if client.write_all(b"a").is_err() {
                break;
            }
            thread::sleep(Duration::from_millis(5));
        }
    });
    let reply = read_head(&mut peer).err().unwrap();
    assert_eq!(reply.status, "408 Request Timeout");
    drop((stream, listener));
    drip.join().unwrap();
}

#[test]
fn seeded_a_connection_without_a_thread_left_is_refused_at_once() {
    let listener = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
    let connect = || {
        let client = TcpStream::connect(listener.local_addr().unwrap()).unwrap();
        (client, listener.accept().unwrap().0)
    };
    let peers = Mutex::default();
    let (_first, stream) = connect();
    let place = || Place::new(&peers, stream.try_clone().unwrap());
    let mut places: Vec<_> = (0..MAX_THREADS).map(|_| place().unwrap()).collect();
    // Those that gave way still have a thread.
    assert_eq!(lock(&peers).waiting.len(), MAX_WAITING);
    let (mut client, stream) = connect();
    assert!(Place::new(&peers, stream).is_none());
    let mut status = [0; 12];
    client.read_exact(&mut status).unwrap();
    assert_eq!(&status, b"HTTP/1.1 503");
    places.pop();
    assert!(place().is_some());
}
