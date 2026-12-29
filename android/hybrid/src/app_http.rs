//! Calls of an app whose TypeScript imports `exact:http` (LLP 1209.001 D1).
//!
//! JavaScript waits in the call for each response. A mutation that an action sends therefore runs
//! on a worker, with a carrier of its own. Every other call may not send a request and keeps its
//! synchronous answer on the owner thread.
use crate::http::{decode_http_headers, encode_http_requests, PendingHttp};
use crate::Session;
use exact_core_engine::ibex_carrier::capsec_carriers::{
    CarrierError, HttpCalls, HttpRequest, HttpResponse, HttpTransport, PendingHop,
};
use exact_core_engine::ibex_carrier::download::Read as ReadDownload;
use exact_core_engine::ibex_carrier::upload::Read as ReadUpload;
use exact_core_engine::ibex_carrier::{IbexAppCarrier, LocalCall, LocalRequest};
use exact_core_engine::Capability;
use exact_engine_api::{Call, CallFailure, CallFailureKind, Engine, Reply};
use std::collections::BTreeMap;
use std::io::Read;
use std::net::{IpAddr, ToSocketAddrs};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{mpsc, Arc, Weak};

#[cfg(exact_app_upload)]
pub mod upload;

#[cfg(not(all(feature = "ibex-carrier", exact_local_calls)))]
compile_error!("exact_app_http needs ibex-carrier and exact_local_calls");

/// A step of one request, for the host's client. `Write`, `Head` and `Read` wait for the
/// server, and `Close` ends them from any thread.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Step {
    /// Takes the length of the body, the address to connect to and the request without its body.
    /// Sends nothing yet.
    Open,
    /// Sends the next part of the body. No answer means that the request failed.
    Write,
    /// Ends the request. Answers with the response headers after `:status`, or with `:error`.
    Head,
    /// Answers with the next part of the body, which is empty at the end.
    Read,
    Close,
    /// Answers with the path on the device of the app file that the data names. It belongs to no
    /// request.
    File,
    /// Answers with the path on the device of the folder that is `app:/data/`. It belongs to no
    /// request.
    Data,
}

/// The bytes of a body in one `Write`.
const PART: usize = 64 * 1024;

/// The host's client. It gets the step, the number of the request and the data of `Open`.
pub type HttpClient = Arc<dyn Fn(Step, u64, &[u8]) -> Option<Vec<u8>> + Send + Sync>;
pub type OwnerWake = Arc<dyn Fn() + Send + Sync>;
type Calls = HttpCalls<Capability>;

#[cfg(exact_app_upload)]
const FILE_BODIES: Result<ReadUpload, &str> = Ok(upload::READ);
#[cfg(not(exact_app_upload))]
const FILE_BODIES: Result<ReadUpload, &str> =
    Err("exactBodyFrom needs an `fs.read` line for its path in `grants`");

#[cfg(exact_app_download)]
const FILE_REPLIES: Result<ReadDownload, &str> =
    Ok(exact_core_engine::ibex_carrier::download::read);
#[cfg(not(exact_app_download))]
const FILE_REPLIES: Result<ReadDownload, &str> =
    Err("exactBodyTo needs an `fs.write` line for its path in `grants`");

/// The carrier of the owner thread. The import needs a transport, and no call there may send.
pub(crate) struct NoRequests;

impl HttpTransport for NoRequests {
    fn resolve_ips(&self, _: &str) -> Result<Vec<IpAddr>, String> {
        Err("requests need the app's worker".into())
    }

    fn file_bodies(&self) -> Result<ReadUpload, &'static str> {
        FILE_BODIES
    }

    fn file_replies(&self) -> Result<ReadDownload, &'static str> {
        FILE_REPLIES
    }

    fn send_hop(
        &self,
        _: &HttpRequest,
        _: IpAddr,
        _: &mut dyn FnMut(usize) -> Result<(), CarrierError>,
    ) -> Result<HttpResponse<Box<dyn Read>>, CarrierError> {
        Err(CarrierError::Transport(
            "requests need the app's worker".into(),
        ))
    }
}

struct Sender {
    calls: Weak<Calls>,
    client: HttpClient,
    next: AtomicU64,
}

/// Dropping it closes the request, also while the worker waits for the server.
struct Hop(HttpClient, u64);

impl Drop for Hop {
    fn drop(&mut self) {
        (self.0)(Step::Close, self.1, &[]);
    }
}

struct Body {
    client: HttpClient,
    id: u64,
    part: std::io::Cursor<Vec<u8>>,
    _hop: PendingHop<Capability>,
}

impl Read for Body {
    fn read(&mut self, buf: &mut [u8]) -> std::io::Result<usize> {
        if self.part.position() == self.part.get_ref().len() as u64 {
            let part = (self.client)(Step::Read, self.id, &[]);
            let ended = || std::io::Error::other("HTTP response interrupted");
            self.part = std::io::Cursor::new(part.ok_or_else(ended)?);
        }
        self.part.read(buf)
    }
}

impl HttpTransport for Sender {
    fn resolve_ips(&self, host: &str) -> Result<Vec<IpAddr>, String> {
        let host = host.trim_start_matches('[').trim_end_matches(']');
        let found = (host, 0).to_socket_addrs().map_err(|e| e.to_string())?;
        Ok(found.map(|address| address.ip()).collect())
    }

    fn file_bodies(&self) -> Result<ReadUpload, &'static str> {
        FILE_BODIES
    }

    #[cfg(exact_app_upload)]
    fn open_file(
        &self,
        path: &str,
    ) -> Result<exact_core_engine::ibex_carrier::upload::AppFile, String> {
        upload::open(&self.client, path)
    }

    fn file_replies(&self) -> Result<ReadDownload, &'static str> {
        FILE_REPLIES
    }

    #[cfg(exact_app_download)]
    fn stage_file(
        &self,
        path: &str,
    ) -> Result<Box<dyn exact_core_engine::ibex_carrier::download::StagedFile>, String> {
        use std::{ffi::OsStr, os::unix::ffi::OsStrExt};
        let folder = (self.client)(Step::Data, 0, &[]).ok_or("the app has no folder")?;
        let folder = std::path::Path::new(OsStr::from_bytes(&folder));
        exact_core_engine::ibex_carrier::download::stage(folder, path)
    }

    fn send_hop(
        &self,
        request: &HttpRequest,
        ip: IpAddr,
        _: &mut dyn FnMut(usize) -> Result<(), CarrierError>,
    ) -> Result<HttpResponse<Box<dyn Read>>, CarrierError> {
        let error = |message: &str| CarrierError::Transport(message.into());
        let bytes = request.body.len() as u64;
        let length = request.file.as_ref().map_or(bytes, |file| file.len);
        let mut frame = length.to_be_bytes().to_vec();
        match ip {
            IpAddr::V4(ip) => {
                frame.push(4);
                frame.extend(ip.octets());
            }
            IpAddr::V6(ip) => {
                frame.push(16);
                frame.extend(ip.octets());
            }
        }
        let id = self.next.fetch_add(1, Ordering::Relaxed);
        frame.extend(
            encode_http_requests(&[PendingHttp {
                id,
                limit: 0,
                picture: false,
                method: request.method.as_str().into(),
                url: request.url.clone(),
                headers: request.headers.clone(),
                body: Vec::new(),
            }])
            .map_err(CarrierError::Transport)?,
        );
        let open = || {
            (self.client)(Step::Open, id, &frame);
            Hop(self.client.clone(), id)
        };
        let hop = Calls::start(&self.calls, open, |_| {}).map_err(CarrierError::Transport)?;
        // `Head` reports the failure that ends the body early.
        let write = |part: &[u8]| (self.client)(Step::Write, id, part).is_some();
        match &request.file {
            #[cfg(exact_app_upload)]
            Some(file) => upload::send(file, write).map_err(|e| error(&e))?,
            _ => drop(request.body.chunks(PART).all(write)),
        }
        let head =
            (self.client)(Step::Head, id, &[]).ok_or_else(|| error("HTTP call cancelled"))?;
        let mut headers = decode_http_headers(&head).map_err(CarrierError::Transport)?;
        if headers.is_empty() {
            return Err(error("the HTTP client sent no status"));
        }
        let (name, value) = headers.remove(0);
        let status = (name == ":status").then(|| value.parse().ok()).flatten();
        Ok(HttpResponse {
            status: status.ok_or_else(|| error(&value))?,
            headers,
            body: Box::new(Body {
                client: self.client.clone(),
                id,
                part: Default::default(),
                _hop: hop,
            }),
        })
    }
}

enum Job {
    Call(Call<Capability>),
    /// The answer to a request that a waiting call made of a module.
    Complete(u64, u64, Result<Vec<u8>, CallFailure>),
    Retire(u64),
}

enum Event {
    Reply(u64, Reply),
    Modules(u64, Vec<LocalRequest>),
}

/// The owner's end. Dropping it cancels each request and ends the worker.
pub(crate) struct AppHttp {
    calls: Arc<Calls>,
    /// The calls on the worker, with the activation that their first module requests keep.
    issued: BTreeMap<u64, (Capability, u64)>,
    /// The call and the request behind each ticket of the module host.
    modules: BTreeMap<u64, (u64, u64)>,
    jobs: mpsc::Sender<Job>,
    events: mpsc::Receiver<Event>,
    /// What the worker takes when it starts. A launch can send before the host has a client.
    idle: Option<(mpsc::Receiver<Job>, mpsc::Sender<Event>)>,
    host: Option<(HttpClient, OwnerWake)>,
}

impl Default for AppHttp {
    fn default() -> Self {
        let (jobs, queue) = mpsc::channel();
        let (post, events) = mpsc::channel();
        Self {
            calls: Default::default(),
            issued: BTreeMap::new(),
            modules: BTreeMap::new(),
            jobs,
            events,
            idle: Some((queue, post)),
            host: None,
        }
    }
}

fn failed() -> Reply {
    Reply::Called(Err(CallFailure::new(
        CallFailureKind::Unavailable,
        "the app's HTTP worker stopped",
    )))
}

impl AppHttp {
    /// Start the worker for the first call that can send.
    fn run(&mut self, carrier: &IbexAppCarrier) {
        if self.host.is_none() || self.issued.is_empty() {
            return;
        }
        let Some((jobs, events)) = self.idle.take() else {
            return;
        };
        let (client, wake) = self.host.take().unwrap();
        let (plan, code) = (carrier.plan().clone(), carrier.bytecode().to_vec());
        let calls = Arc::downgrade(&self.calls);
        // Without a worker the owner finds the channel closed.
        let _ = std::thread::Builder::new()
            .name("exact-app-http".into())
            .spawn(move || {
                let sender = Sender {
                    calls: calls.clone(),
                    client,
                    next: AtomicU64::new(1),
                };
                let carrier = IbexAppCarrier::from_plan(plan, code, Default::default())
                    .and_then(|carrier| carrier.with_http_transport(Arc::new(sender)));
                // A mutation that sends can also keep a secret, so this carrier shares the store.
                #[cfg(exact_app_secrets)]
                let carrier = carrier.and_then(crate::kept_secrets::keep);
                let carrier = carrier.map(IbexAppCarrier::with_local_arrays);
                let Ok(carrier) = carrier else {
                    drop(events);
                    return wake();
                };
                work(&carrier, &calls, jobs, |event| {
                    let sent = events.send(event).is_ok();
                    wake();
                    sent
                });
            });
    }
}

/// Serve the jobs in their order. A call that waits for a module lets the next one run.
fn work(
    carrier: &IbexAppCarrier,
    calls: &Weak<Calls>,
    jobs: mpsc::Receiver<Job>,
    post: impl Fn(Event) -> bool,
) {
    let mut waiting = BTreeMap::<u64, LocalCall>::new();
    for job in jobs {
        let (ticket, call) = match job {
            Job::Call(call) => {
                let info = call.capability.info();
                Calls::enter(calls, info.ticket);
                let started = carrier.start_local_answer(&call, info.kind());
                (info.ticket, started)
            }
            Job::Complete(ticket, request, result) => {
                let Some(mut call) = waiting.remove(&ticket) else {
                    continue;
                };
                Calls::enter(calls, ticket);
                if call.complete_reply(request, result).is_err() {
                    post(Event::Reply(ticket, failed()));
                    continue;
                }
                (ticket, call)
            }
            Job::Retire(ticket) => {
                waiting.remove(&ticket);
                continue;
            }
        };
        let mut call = call;
        let event = match call.take_reply() {
            Some(reply) => Event::Reply(ticket, reply),
            None => {
                let requests = call.take_requests();
                waiting.insert(ticket, call);
                Event::Modules(ticket, requests)
            }
        };
        if !post(event) {
            return;
        }
    }
}

impl Session {
    /// Give the calls that can send a request the host's client. `wake` runs on the worker, and
    /// the host then calls [`Session::wake_app_http`] on the owner thread.
    pub fn install_app_http(&mut self, client: HttpClient, wake: OwnerWake) {
        self.app_http.host = Some((client, wake));
        if let Some(carrier) = &self.ibex {
            self.app_http.run(carrier);
        }
    }

    /// Take what the worker posted. When this is true, the host takes the next revision and the
    /// requests to modules.
    pub fn wake_app_http(&mut self, now_ms: u64) -> bool {
        let fenced = self.sync_auth_fence_at(now_ms);
        let answered = self.drain_app_http();
        if answered {
            self.pump_loader(now_ms);
        }
        fenced || answered
    }

    /// Hand a call that can send a request to the worker. Any other call comes back.
    pub(crate) fn send_app_http(
        &mut self,
        call: Call<Capability>,
        activation: u64,
    ) -> Option<Call<Capability>> {
        let info = call.capability.info();
        let Some(carrier) = (self.ibex.as_ref()).filter(|c| c.sends(&call, info.kind())) else {
            return Some(call);
        };
        let http = &mut self.app_http;
        http.calls.issue(info.ticket, call.capability.clone());
        http.issued
            .insert(info.ticket, (call.capability.clone(), activation));
        let _ = http.jobs.send(Job::Call(call));
        http.run(carrier);
        None
    }

    /// Cancel the calls that no longer apply and deliver what the worker finished.
    pub(crate) fn drain_app_http(&mut self) -> bool {
        let http = &mut self.app_http;
        let engine = &self.engine;
        http.issued.retain(|&ticket, (cap, _)| {
            let live = engine.check_reply_admitted(cap).is_ok();
            if !live {
                http.calls.finish([ticket].into_iter());
                let _ = http.jobs.send(Job::Retire(ticket));
            }
            live
        });
        http.modules
            .retain(|_, (ticket, _)| http.issued.contains_key(ticket));
        let mut progressed = false;
        loop {
            let http = &mut self.app_http;
            let (ticket, reply) = match http.events.try_recv() {
                Ok(Event::Reply(ticket, reply)) => (ticket, reply),
                Ok(Event::Modules(ticket, requests)) => {
                    if let Some((cap, activation)) = http.issued.get_mut(&ticket) {
                        let activation = std::mem::take(activation);
                        for request in requests {
                            let module = self.local_calls.issue(
                                cap.clone(),
                                &request.package,
                                &request.operation,
                                &request.args,
                                activation,
                            );
                            http.modules.insert(module, (ticket, request.id));
                        }
                        progressed = true;
                    }
                    continue;
                }
                Err(mpsc::TryRecvError::Empty) => return progressed,
                Err(mpsc::TryRecvError::Disconnected) => match http.issued.keys().next() {
                    Some(&ticket) => (ticket, failed()),
                    None => return progressed,
                },
            };
            http.calls.finish([ticket].into_iter());
            if let Some((cap, _)) = http.issued.remove(&ticket) {
                let _ = self.engine.deliver(&cap, reply);
                progressed = true;
            }
        }
    }

    /// Pass the answer of a module on if the worker asked for it.
    pub(crate) fn complete_app_http(
        &mut self,
        module: u64,
        result: &Result<Vec<u8>, CallFailure>,
    ) -> bool {
        let Some((ticket, request)) = self.app_http.modules.remove(&module) else {
            return false;
        };
        let _ = (self.app_http.jobs).send(Job::Complete(ticket, request, result.clone()));
        true
    }
}
