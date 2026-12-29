//! Runs `app.ts` without a network. A request goes to the session's thread: a test decides its
//! reply, and an opened session keeps it for `exact answer`. One thread runs every function, as
//! on a device: a function that waits in `fetch` keeps the calls after it waiting. The threads
//! take turns, so a run never depends on timing.
mod actor;
pub(crate) mod sockets;

use crate::carried::{failed, retired, Hostless, Issued, ModuleNotice, ModuleWorker};
use crate::state::{Seen, State};
use crate::test_driver::NativeAnswers as Local;
use crate::test_faults::{refused, Faults, KeptSecrets};
use actor::{Actor, Exchange, Input, Turn};
use exact_engine_api::{CallFailure, CallFailureKind, Kind, Reply, Ticket, Work};
use exact_engine_carrier::{Answered, Asked, Heard};
use exact_js_ibex::actor::http::FetchReply;
use exact_js_ibex::capsec_carriers::{CarrierError, HttpRequest, HttpResponse, HttpTransport};
use exact_js_ibex::carrier::HostlessCarrier;
use exact_js_ibex::upload;
use sockets::Sockets;
use std::collections::{BTreeMap, VecDeque};
use std::fs::File;
use std::io::{Read, Seek, SeekFrom};
use std::net::{IpAddr, Ipv4Addr, Ipv6Addr};
use std::path::PathBuf;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, Ordering::Relaxed};
use std::sync::mpsc::{channel, sync_channel, Receiver, Sender, SyncSender};
use std::sync::Arc;

enum Command {
    Function {
        target: (String, Kind),
        source: String,
        args: Vec<u8>,
    },
    /// An input of the actor at a time of the test.
    Actor(f64, Input),
}

/// What the script did last.
enum Step {
    /// It waits in `fetch` until the reply is sent, or fails when the sender is dropped.
    Requested(HttpRequest, SyncSender<Reply>),
    /// It sends the app file with this path, and waits for the file that stands for it. Its `fetch`
    /// fails when the sender is dropped.
    Opens(String, SyncSender<PathBuf>),
    Replied(Reply),
    /// The actor ended its turn.
    Turned(Turn),
    /// A request of the actor ended.
    Fetched(FetchReply),
}

struct Transport(Sender<Step>);

impl HttpTransport for Transport {
    /// The grant check needs an address. A `.local` name gets one of the local network, and any
    /// other that is not this machine's a public one.
    fn resolve_ips(&self, host: &str) -> Result<Vec<IpAddr>, String> {
        let literal = host.trim_start_matches('[').trim_end_matches(']');
        Ok(match literal.parse() {
            Ok(ip) => vec![ip],
            Err(_) if host == "localhost" || host.ends_with(".localhost") => {
                vec![Ipv6Addr::LOCALHOST.into(), Ipv4Addr::LOCALHOST.into()]
            }
            Err(_) if host.trim_end_matches('.').ends_with(".local") => {
                vec![Ipv4Addr::new(169, 254, 1, 1).into()]
            }
            Err(_) => vec![Ipv4Addr::new(93, 184, 216, 34).into()],
        })
    }

    fn file_bodies(&self) -> Result<upload::Read, &'static str> {
        Ok(upload::read)
    }

    fn open_file(&self, path: &str) -> Result<upload::AppFile, String> {
        let (reply, answer) = sync_channel(1);
        let _ = self.0.send(Step::Opens(path.into(), reply));
        let file = answer.recv().map_err(|_| "`exact test` can send only a file that a `pick` step chose since the app was launched or reloaded, and `exact open` can send none. Try the rest of the function here, and the upload in the app")?;
        upload::whole(File::open(file).map_err(|e| e.to_string())?)
    }

    fn send_hop(
        &self,
        request: &HttpRequest,
        _: IpAddr,
        _: &mut dyn FnMut(usize) -> Result<(), CarrierError>,
    ) -> Result<HttpResponse<Box<dyn std::io::Read>>, CarrierError> {
        let (reply, answer) = sync_channel(1);
        let mut request = request.clone();
        if let Some(part) = request.file.take() {
            let mut file = &part.file;
            file.seek(SeekFrom::Start(part.start))
                .and_then(|_| file.take(part.len).read_to_end(&mut request.body))
                .map_err(|e| CarrierError::Transport(e.to_string()))?;
            part.progress.record(part.len);
        }
        let _ = self.0.send(Step::Requested(request, reply));
        match answer.recv() {
            Ok(Reply::Response {
                status,
                headers,
                body,
            }) => Ok(HttpResponse {
                status,
                headers,
                body: Box::new(std::io::Cursor::new(body)),
            }),
            Ok(Reply::Failed { message, .. }) => Err(CarrierError::Transport(message)),
            Ok(_) => unreachable!("a request gets a response or a failure"),
            Err(_) => Err(CarrierError::Transport("the request was cancelled".into())),
        }
    }
}

/// Give a function the file that a `pick` step chose for this path.
fn open(path: &str, reply: SyncSender<PathBuf>, faults: Option<&Faults>) {
    if let Some(file) = faults.and_then(|f| f.lock().picked.get(path).cloned()) {
        let _ = reply.send(file);
    }
}

pub(crate) struct Script {
    steps: Receiver<Step>,
    commands: Sender<Command>,
    /// Whether the function that runs is one whose reply the walk withholds.
    withheld: Arc<AtomicBool>,
    thread: Option<std::thread::JoinHandle<()>>,
}

impl Script {
    pub fn start(
        plan: Vec<u8>,
        bytecode: Vec<u8>,
        local: Option<Local>,
        secrets: KeptSecrets,
        zone: Option<Arc<tz::TimeZoneRef<'static>>>,
    ) -> Result<Self, String> {
        let (commands, received) = channel::<Command>();
        let (step, steps) = channel();
        let (opened, open) = sync_channel(1);
        let withheld = Arc::new(AtomicBool::new(false));
        let left = withheld.clone();
        let run = move || {
            let http = Arc::new(Transport(step.clone()));
            let local = local.map(|local| {
                Rc::new(Box::new(move |request| {
                    if left.load(Relaxed) {
                        let why = "the function waits for a withheld reply";
                        return Err(CallFailure::new(CallFailureKind::Unavailable, why));
                    }
                    local(request)
                }) as Local)
            });
            let answers = local.clone().map(|local| Box::new(move |r| local(r)) as _);
            let secrets = Some(Arc::new(secrets) as _);
            let carrier = HostlessCarrier::open(&plan, bytecode, http, answers, secrets);
            let mut carrier = match carrier {
                Ok(carrier) => carrier,
                Err(why) => return drop(opened.send(Err(why))),
            };
            if let Some(zone) = zone {
                carrier = carrier.with_test_zone(zone);
            }
            let mut actor = None;
            let _ = opened.send(Ok(()));
            for command in received {
                let _ = step.send(match command {
                    Command::Function {
                        target: (target, kind),
                        source,
                        args,
                    } => Step::Replied(carrier.reply((&target, kind), &source, &args)),
                    Command::Actor(now_ms, input) => {
                        let actor = actor.get_or_insert_with(Actor::new);
                        Step::Turned(actor.run(carrier.app(), (now_ms, input), local.as_deref()))
                    }
                });
            }
        };
        let thread = std::thread::Builder::new()
            .name("exact-test-ibex".into())
            .spawn(run)
            .map_err(|why| format!("start app.ts: {why}"))?;
        open.recv()
            .map_err(|_| "app.ts stopped as it started".to_string())??;
        Ok(Self {
            steps,
            commands,
            withheld,
            thread: Some(thread),
        })
    }

    fn call(&self, issued: &Issued, source: String, args: Vec<u8>) {
        let target = (issued.target.clone(), issued.capability.kind());
        let _ = self.commands.send(Command::Function {
            target,
            source,
            args,
        });
    }

    fn next(&self) -> Step {
        let stopped = |_| Step::Replied(failed("app.ts", "its thread stopped"));
        self.steps.recv().unwrap_or_else(stopped)
    }

    fn turn(&self, now_ms: f64, input: Input) -> Turn {
        let _ = self.commands.send(Command::Actor(now_ms, input));
        match self.next() {
            Step::Turned(turn) => turn,
            // The thread stopped.
            _ => Turn {
                ended: true,
                ..Turn::default()
            },
        }
    }

    /// Fail every request until the function ends. Its result has no caller.
    fn abandon(&self) {
        while !matches!(self.next(), Step::Replied(_)) {}
    }

    /// The verifier's walk withholds the reply to a request, as it does for a Contract source.
    /// The function still waits in the walk, so nothing it does after its `fetch` fails reaches a
    /// module.
    pub fn withholding(self) -> ModuleWorker {
        Box::new(move |issued, source, args| {
            self.call(&issued, source, args);
            match self.next() {
                Step::Replied(reply) => Some(reply),
                step @ (Step::Requested(..) | Step::Opens(..)) => {
                    self.withheld.store(true, Relaxed);
                    drop(step);
                    self.abandon();
                    self.withheld.store(false, Relaxed);
                    None
                }
                Step::Turned(_) | Step::Fetched(_) => unreachable!("the walk has no actor"),
            }
        })
    }
}

impl Drop for Script {
    fn drop(&mut self) {
        // A function that waits for the session fails once these are gone, and the thread ends.
        (self.steps, self.commands) = (channel().1, channel().0);
        if let Some(thread) = self.thread.take() {
            let _ = thread.join();
        }
    }
}

#[derive(Clone)]
struct Call {
    key: u64,
    issued: Issued,
}

impl Call {
    fn ticket(&self) -> Ticket {
        self.issued.capability.ticket
    }

    fn work(&self, request: HttpRequest) -> Seen {
        Work {
            capability: self.issued.capability.clone(),
            target: self.issued.target.clone(),
            method: request.method.as_str().into(),
            url: request.url,
            headers: request.headers,
            body: request.body,
            forced: false,
            cacheable: false,
        }
    }
}

/// What the session decides for a script.
pub(crate) trait Door {
    fn live(&self, ticket: Ticket) -> bool;
    /// It grows with each reset of navigation, which ends the actor.
    fn epoch(&self) -> u64;
    fn now_ms(&self) -> f64;
    /// The reply to a request, or `None` while the session holds it.
    fn request(&mut self, work: Seen, id: u64, faults: Option<&Faults>) -> Option<Reply>;
}

/// Run the calls the engine released, and deliver the replies the session released, in order.
/// Whether a reply was delivered.
pub(crate) fn run<E: crate::Carries + crate::Resolved + crate::Provenance>(
    state: &mut State<E>,
    carried: &mut Option<Hostless>,
    faults: Option<&Faults>,
) -> bool {
    let mut scripts = carried.as_mut().and_then(Hostless::scripts);
    let mut moved = false;
    loop {
        if let Some(scripts) = &mut scripts {
            let restarted = std::mem::take(&mut state.restarted);
            scripts.end(|ticket| !restarted && state.live(ticket));
            scripts.follow_navigation(state.epoch(), faults);
            scripts.advance(state, faults);
        }
        let Some(ready) = state.next_released() else {
            break;
        };
        moved = true;
        match (ready.request, &mut scripts) {
            (Some(id), Some(scripts)) => scripts.answer(id, ready.reply, state, faults),
            _ => state.land_released(ready, faults),
        }
    }
    if let Some(scripts) = scripts {
        let parked = scripts.parked.as_ref().map(|(_, id, _)| *id);
        let requests = scripts.actor.fetches.keys().copied().chain(parked);
        // A function that waits in `fetch` keeps the timers and the sockets waiting too.
        let actor = &scripts.actor;
        let timer = actor.timer.into_iter().chain(actor.sockets.due());
        let timer = timer.reduce(f64::min).filter(|_| scripts.parked.is_none());
        state.wait_for_scripts(scripts.unanswered().collect(), requests.collect(), timer);
        let cancelled = std::mem::take(&mut scripts.cancelled);
        if let Some(carried) = carried {
            for key in cancelled {
                carried.cancel(key);
            }
        }
    }
    moved
}

/// What the script's thread does next.
enum Job {
    Function(Call, String, Vec<u8>),
    /// An input of the actor, and what led to it.
    Actor(Option<Cause>, Input),
}

/// What led to an input of the actor.
#[derive(Clone)]
struct Cause {
    /// The requests that follow are reported under this call.
    call: Call,
    /// The last request before the input failed.
    refused: bool,
    /// Whether a reply that came by now failed one of the requests that left together with it.
    any_refused: Arc<AtomicBool>,
}

/// The error that a call of the actor threw, without the name of its source.
fn thrown(reply: &Reply) -> Option<&str> {
    let Reply::Called(Err(failure)) = reply else {
        return None;
    };
    failure.message.split_once(": ").map(|(_, error)| error)
}

/// The session actor as the engine's thread sees it.
#[derive(Default)]
struct Session {
    sources: Vec<String>,
    epoch: u64,
    /// The calls it has not answered, by key.
    calls: BTreeMap<u64, Call>,
    /// Its requests whose replies the session holds, by number.
    fetches: BTreeMap<u64, (Cause, SyncSender<Reply>, Exchange)>,
    /// When its next timer is due.
    timer: Option<f64>,
    sockets: Sockets,
    /// What the requests of a timer or a socket are reported under: the last call of this module.
    caller: Option<Cause>,
}

/// The calls of one session. Its commands or test steps answer the requests.
pub(crate) struct Scripts {
    /// The function that waits in `fetch`, and the number of its request. Dropped before
    /// `script`, whose thread would wait for it.
    parked: Option<(Call, u64, SyncSender<Reply>)>,
    queue: VecDeque<Job>,
    actor: Session,
    /// The keys of calls that ended without an answer.
    cancelled: Vec<u64>,
    requests: u64,
    script: Script,
    hear: ModuleNotice,
}

impl Scripts {
    /// The functions that `actor` names share one module, which a reset of navigation ends.
    pub fn new(script: Script, actor: Vec<String>, hear: ModuleNotice) -> Self {
        Self {
            parked: None,
            queue: VecDeque::new(),
            actor: Session {
                sources: actor,
                ..Session::default()
            },
            cancelled: Vec::new(),
            requests: 0,
            script,
            hear,
        }
    }

    /// Whether the actor runs this source.
    pub fn shares(&self, source: &String) -> bool {
        self.actor.sources.contains(source)
    }

    pub fn ask(&mut self, issued: Issued, Asked { key, source, args }: Asked) {
        let call = Call { key, issued };
        let job = if self.shares(&source) {
            self.actor.calls.insert(key, call.clone());
            let cause = Cause {
                call,
                refused: false,
                any_refused: Arc::default(),
            };
            Job::Actor(Some(cause), Input::Call { key, source, args })
        } else {
            Job::Function(call, source, args)
        };
        self.queue.push_back(job);
    }

    /// End the functions whose calls are not `live`. The actor goes on without a caller.
    fn end(&mut self, live: impl Fn(Ticket) -> bool) {
        if let Some((call, _, reply)) = self.parked.take_if(|(call, ..)| !live(call.ticket())) {
            drop(reply);
            self.script.abandon();
            self.cancelled.push(call.key);
        }
        self.queue.retain(|job| {
            let Job::Function(call, ..) = job else {
                return true;
            };
            let live = live(call.ticket());
            if !live {
                self.cancelled.push(call.key);
            }
            live
        });
    }

    /// Run calls in order until one waits for a reply that the session holds.
    fn advance(&mut self, door: &mut dyn Door, faults: Option<&Faults>) {
        while self.parked.is_none() {
            match self.queue.pop_front() {
                Some(Job::Function(call, source, args)) => {
                    self.script.call(&call.issued, source, args);
                    self.follow(call, door, faults);
                }
                Some(Job::Actor(cause, input)) => self.turn(cause, input, door, faults),
                None => {
                    let now = door.now_ms();
                    let input = if let Some((id, event)) = self.actor.sockets.next(now, faults) {
                        Input::Socket(id, event)
                    } else if self.actor.timer.is_some_and(|due| due <= now) {
                        Input::Timer
                    } else {
                        break;
                    };
                    self.turn(self.actor.caller.clone(), input, door, faults);
                }
            }
        }
    }

    /// Reset the actor when navigation was reset.
    fn follow_navigation(&mut self, epoch: u64, faults: Option<&Faults>) {
        let same = std::mem::replace(&mut self.actor.epoch, epoch) == epoch;
        if !same && !self.actor.sources.is_empty() {
            self.reset_actor(faults);
        }
    }

    /// The calls asked after this run on the new module.
    fn reset_actor(&mut self, faults: Option<&Faults>) {
        self.end_actor(faults);
        self.queue.push_front(Job::Actor(None, Input::Reset));
    }

    /// Drop the requests of the actor, and fail the calls it has not started.
    fn end_actor(&mut self, faults: Option<&Faults>) {
        self.actor.fetches.clear();
        self.actor.timer = None;
        self.actor.sockets = Sockets::default();
        let jobs = std::mem::take(&mut self.queue);
        for job in jobs {
            match job {
                Job::Function(..) => self.queue.push_back(job),
                Job::Actor(_, Input::Call { key, source, .. }) => {
                    self.settle(key, retired(&source), faults);
                }
                Job::Actor(..) => {}
            }
        }
    }

    fn turn(
        &mut self,
        cause: Option<Cause>,
        input: Input,
        door: &mut dyn Door,
        faults: Option<&Faults>,
    ) {
        let reset = matches!(input, Input::Reset);
        if let (Input::Call { .. }, Some(cause)) = (&input, &cause) {
            self.actor.caller = Some(cause.clone());
        }
        let turn = self.script.turn(door.now_ms(), input);
        self.actor.timer = turn.timer;
        // The call that sent these requests can throw for an earlier one of them, and so can the
        // calls that share its promise.
        let excused = cause.as_ref().and_then(|cause| {
            let any = cause.any_refused.fetch_or(cause.refused, Relaxed);
            let (_, reply) = turn
                .replies
                .iter()
                .find(|(key, _)| *key == cause.call.key)?;
            thrown(reply).filter(|_| any).map(str::to_owned)
        });
        let refused = cause.as_ref().is_some_and(|cause| cause.refused);
        for (key, reply) in turn.replies {
            if let (Some(call), Some(faults)) = (self.actor.calls.get(&key), faults) {
                let refused = refused || excused.is_some() && thrown(&reply) == excused.as_deref();
                faults.lock().settled.insert(call.ticket(), refused);
            }
            self.settle(key, reply, faults);
        }
        if let Some(faults) = faults {
            for why in turn.faults {
                let failure = CallFailure::new(CallFailureKind::Unavailable, why);
                faults.lock().called("dataActor".into(), &Err(failure));
            }
        }
        if turn.ended && !reset {
            self.end_actor(faults);
        }
        if !turn.ended {
            for request in turn.sockets {
                self.actor.sockets.request(request, door.now_ms(), faults);
            }
        }
        let Some(cause) = cause else {
            return;
        };
        // Its modules answer after the calls that already wait, as on a device.
        for (operation, request) in turn.operations {
            let input = Input::Operation(operation, request);
            self.queue.push_back(Job::Actor(Some(cause.clone()), input));
        }
        let any_refused = Arc::<AtomicBool>::default();
        for fetch in turn.fetches {
            let Ok(exchange) = Exchange::start(fetch) else {
                return self.reset_actor(faults);
            };
            let cause = Cause {
                any_refused: any_refused.clone(),
                ..cause.clone()
            };
            self.exchange(cause, exchange, door, faults);
        }
    }

    /// Follow a request of the actor until the session holds its reply or it ends.
    fn exchange(
        &mut self,
        mut cause: Cause,
        exchange: Exchange,
        door: &mut dyn Door,
        faults: Option<&Faults>,
    ) {
        loop {
            match exchange.next(faults) {
                Ok((request, waiting)) => {
                    self.requests += 1;
                    match door.request(cause.call.work(request), self.requests, faults) {
                        Some(reply) => {
                            cause.refused = refused(&reply);
                            let _ = waiting.send(reply);
                        }
                        None => {
                            let held = (cause, waiting, exchange);
                            self.actor.fetches.insert(self.requests, held);
                            return;
                        }
                    }
                }
                Err(Some(reply)) => {
                    let job = Job::Actor(Some(cause), Input::Fetched(reply));
                    return self.queue.push_back(job);
                }
                Err(None) => return self.reset_actor(faults),
            }
        }
    }

    /// Answer a call of the actor.
    fn settle(&mut self, key: u64, reply: Reply, faults: Option<&Faults>) {
        if let Some(call) = self.actor.calls.remove(&key) {
            self.finish(call, reply, faults);
        }
    }

    fn finish(&mut self, call: Call, reply: Reply, faults: Option<&Faults>) {
        if let (Reply::Called(result), Some(faults)) = (&reply, faults) {
            faults.lock().called(call.issued.target, result);
        }
        let key = call.key;
        (self.hear)(Heard::Answered(Answered { key, reply }));
    }

    fn answer(&mut self, request: u64, reply: Reply, door: &mut dyn Door, faults: Option<&Faults>) {
        if let Some((call, _, waiting)) = self.parked.take_if(|(_, id, _)| *id == request) {
            let _ = waiting.send(reply);
            self.follow(call, door, faults);
        } else if let Some((mut cause, waiting, exchange)) = self.actor.fetches.remove(&request) {
            cause.refused = refused(&reply);
            let _ = waiting.send(reply);
            self.exchange(cause, exchange, door, faults);
        }
    }

    fn follow(&mut self, call: Call, door: &mut dyn Door, faults: Option<&Faults>) {
        loop {
            match self.script.next() {
                Step::Requested(request, waiting) => {
                    self.requests += 1;
                    match door.request(call.work(request), self.requests, faults) {
                        Some(reply) => drop(waiting.send(reply)),
                        None => {
                            self.parked = Some((call, self.requests, waiting));
                            return;
                        }
                    }
                }
                Step::Opens(path, reply) => open(&path, reply, faults),
                Step::Replied(reply) => return self.finish(call, reply, faults),
                Step::Turned(_) | Step::Fetched(_) => unreachable!("a function runs"),
            }
        }
    }

    fn unanswered(&self) -> impl Iterator<Item = Ticket> + '_ {
        let parked = self.parked.iter().map(|(call, ..)| call);
        let queued = self.queue.iter().filter_map(|job| match job {
            Job::Function(call, ..) => Some(call),
            Job::Actor(..) => None,
        });
        let actor = self.actor.calls.values();
        parked.chain(queued).chain(actor).map(Call::ticket)
    }
}
