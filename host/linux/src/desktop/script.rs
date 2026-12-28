//! Connect the shared application worker to GTK packages and collections.
use super::*;
#[cfg(all(feature = "origin", feature = "script"))]
use crate::worker::Request;
#[cfg(feature = "script")]
use crate::worker::Requests;
#[cfg(feature = "documents")]
pub(super) use crate::worker::Store;
#[cfg(feature = "script")]
pub(super) use crate::worker::Worker;
#[cfg(all(feature = "account", feature = "script"))]
use crate::worker::QUEUE_CAPACITY;
#[cfg(feature = "origin")]
use crate::Answer;
#[cfg(all(feature = "origin", feature = "providers"))]
use exact_engine_api::{CallFailure, CallFailureKind};
#[cfg(feature = "origin")]
use exact_engine_api::{Reply, Verdict};
#[cfg(any(feature = "script", feature = "origin"))]
use exact_plan::Plan;
#[cfg(feature = "script")]
use std::path::PathBuf;
#[cfg(all(feature = "account", feature = "script"))]
use std::sync::mpsc::SyncSender;
#[cfg(feature = "origin")]
use std::sync::Arc;

#[cfg(feature = "script")]
pub fn run<const MOTION: bool, const TRANSFER: bool, S: Requests + Default>() -> Result<(), String>
{
    let provider = match S::HTTP {
        true => api::DataWindow::ScriptHttp.presenter(MOTION, TRANSFER),
        false => api::DataWindow::Script.presenter(MOTION, TRANSFER),
    };
    let Some((bundle, dev, entry)) = entry::package_for::<MOTION>(provider)? else {
        return Ok(());
    };
    let (mut app, plan) = bundle.decode(|data| match S::HTTP {
        true => api::script::decode_sending::<MOTION>(data, provider),
        false => api::script::decode_window::<MOTION>(data, provider),
    })?;
    if S::HTTP
        && std::env::args_os()
            .nth(1)
            .is_some_and(|arg| arg == "--verify")
    {
        return entry::check_surfaces(&app);
    }
    if dev && !app.dev {
        return Err("Use a development build for --dev".into());
    }
    entry.admit(&plan)?;
    let Some(entry) = entry.first(&plan, dev)? else {
        return Ok(());
    };
    let Some(api::Payload::Script(module)) = app.payload.take() else {
        return Err("Missing app.ts module".into());
    };
    let open = opener::<S>(data_dir(&app), module);
    windows::run::<MOTION, _>(app, plan, entry, dev, open)
}

/// Starts the worker of each window. The windows share the app's folder, and each has its own
/// picked files.
#[cfg(feature = "script")]
pub(super) fn opener<S: Requests + Default>(
    folder: Result<PathBuf, String>,
    module: Vec<u8>,
) -> impl Fn(&Plan) -> Result<Worker<false, S>, String> {
    move |plan| {
        let files = S::default();
        files.keep(folder.clone());
        Worker::open(plan.clone(), module.clone(), None, files)
    }
}

#[cfg(feature = "origin")]
type Capability = exact_engine_origin::Capability;

/// Opens the calls of a collection's window once its plan is known.
#[cfg(feature = "origin")]
pub(super) type Connect =
    Box<dyn FnOnce(&Plan, Sender<Action>) -> Result<CollectionCalls<Capability>, String> + Send>;

/// Take app.ts out of `app`. Only a program that names its own `S` links an HTTP client.
#[cfg(all(feature = "origin", feature = "script"))]
pub(super) fn connect<S: Requests + Default>(app: &mut api::App) -> Option<Connect> {
    let Some(api::Payload::DeviceScript(_, module)) = &mut app.payload else {
        return None;
    };
    let module = std::mem::take(module);
    let folder = data_dir(app);
    Some(Box::new(move |plan, input| {
        let worker = opener::<S>(folder, module)(plan)?;
        Ok(CollectionCalls::attach(worker, input))
    }))
}

/// The worker of app.ts, whatever it links.
#[cfg(all(feature = "origin", feature = "script"))]
trait Script: Send {
    fn enqueue(&self, request: Request);
    fn cancel(&mut self, key: u64);
}

#[cfg(all(feature = "origin", feature = "script"))]
impl<S: Requests> Script for Worker<false, S> {
    fn enqueue(&self, request: Request) {
        Worker::enqueue(self, request);
    }

    fn cancel(&mut self, key: u64) {
        crate::Calls::cancel(self, key);
    }
}

#[cfg(feature = "origin")]
enum Destination {
    #[cfg(feature = "script")]
    Script(Box<dyn Script>),
    #[cfg(feature = "providers")]
    Linked(Box<crate::providers::Services>),
}

#[cfg(feature = "origin")]
impl Destination {
    fn cancel(&mut self, key: u64) {
        match self {
            #[cfg(feature = "script")]
            Self::Script(worker) => worker.cancel(key),
            #[cfg(feature = "providers")]
            Self::Linked(services) => crate::Calls::cancel(&mut **services, key),
        }
    }
}

/// What a call receives.
#[cfg(feature = "origin")]
pub(super) enum Arrived {
    Reply(Reply),
    /// The value of a stream, with its number.
    #[cfg(feature = "providers")]
    Value(u64, exact_plan::Value),
}

#[cfg(feature = "origin")]
pub(super) struct CollectionCalls<C> {
    worker: Destination,
    replies: Arc<crate::answer::Mailbox>,
    pending: HashMap<u64, C>,
    next: u64,
}

#[cfg(feature = "origin")]
impl<C: Clone> CollectionCalls<C> {
    #[cfg(feature = "providers")]
    pub(super) fn linked(services: crate::providers::Services, input: Sender<Action>) -> Self {
        Self::new(Destination::Linked(Box::new(services)), move || {
            let _ = input.send(Action::Wake);
        })
    }

    #[cfg(feature = "script")]
    fn attach<S: Requests>(worker: Worker<false, S>, input: Sender<Action>) -> Self {
        let live = Arc::downgrade(&worker.owner);
        Self::new(Destination::Script(Box::new(worker)), move || {
            if live.upgrade().is_some() {
                let _ = input.send(Action::Wake);
            }
        })
    }

    fn new(worker: Destination, wake: impl Fn() + Send + 'static) -> Self {
        let replies = Arc::new(crate::answer::Mailbox::default());
        replies.wake_with(Box::new(wake));
        Self {
            worker,
            replies,
            pending: HashMap::new(),
            next: 0,
        }
    }

    /// End the calls that the engine cancelled, and with them what they started.
    pub(super) fn retire(&mut self, cancelled: impl Fn(&C) -> bool) {
        self.pending.retain(|&id, capability| {
            let live = !cancelled(capability);
            if !live {
                self.worker.cancel(id);
            }
            live
        });
    }

    /// Only a call that `kind` says is a mutation's can send requests, and only one that a press
    /// has `activated` can read the clipboard.
    pub(super) fn dispatch(
        &mut self,
        calls: Vec<exact_engine_api::Call<C>>,
        activated: bool,
        kind: impl Fn(&C) -> Option<exact_engine_api::Kind>,
    ) {
        for call in calls {
            let id = self.next;
            self.next = id.checked_add(1).expect("application call id exhausted");
            let kind = kind(&call.capability);
            self.pending.insert(id, call.capability);
            let answer = Answer::to(id, self.replies.clone());
            #[cfg(feature = "script-worker")]
            let answer = match kind {
                Some(kind) => answer.issued_for(call.target, kind),
                None => answer,
            };
            #[cfg(not(feature = "script-worker"))]
            let _ = kind;
            #[cfg(feature = "providers")]
            let answer = {
                let mut answer = answer;
                answer.activated = activated;
                answer
            };
            #[cfg(not(feature = "providers"))]
            let _ = activated;
            match &mut self.worker {
                #[cfg(feature = "script")]
                Destination::Script(worker) => worker.enqueue(Request {
                    source: call.source,
                    args: call.args,
                    answer,
                }),
                #[cfg(feature = "providers")]
                Destination::Linked(services) => {
                    use crate::Calls;
                    use exact_plan::Value;
                    match Value::from_bytes(&call.args) {
                        Ok(Value::List(args)) => services.call(&call.source, &args, answer),
                        Ok(arg) => services.call(&call.source, &[arg], answer),
                        Err(e) => answer.give(Err(format!("Invalid collection call: {e:?}"))),
                    }
                }
            }
        }
        #[cfg(feature = "notifications")]
        match &mut self.worker {
            Destination::Linked(services) => crate::Calls::flush_reminders(&mut **services),
            #[cfg(feature = "script")]
            Destination::Script(_) => {}
        }
    }

    #[cfg(feature = "clipboard")]
    pub(super) fn write_text(&self, text: &str) {
        match &self.worker {
            Destination::Linked(services) => crate::Calls::write_text(&**services, text),
            #[cfg(feature = "script")]
            Destination::Script(_) => {}
        }
    }

    #[cfg(all(feature = "script", any(test, feature = "account")))]
    pub(super) fn drain(&mut self, mut deliver: impl FnMut(C, exact_engine_api::Reply)) {
        self.receive(|capability, arrived| {
            #[cfg_attr(not(feature = "providers"), allow(irrefutable_let_patterns))]
            if let Arrived::Reply(reply) = arrived {
                deliver(capability.clone(), reply);
            }
            Verdict::Accepted
        });
    }

    /// Give each reply and each value of a stream to `deliver`, in order. The page ends a stream
    /// whose value it cannot take.
    pub(super) fn receive(&mut self, mut deliver: impl FnMut(&C, Arrived) -> Verdict) {
        use crate::answer::Mail;
        for message in self.replies.take(true) {
            match message {
                Mail::Called(id, result) => {
                    if let Some(capability) = self.pending.remove(&id) {
                        deliver(&capability, Arrived::Reply(Reply::Called(result)));
                    }
                }
                #[cfg(feature = "providers")]
                Mail::Sent(id, line) => {
                    let (first, values) = line.take();
                    for (sequence, value) in (first..).zip(values) {
                        let Some(capability) = self.pending.get(&id) else {
                            break;
                        };
                        let shown = value.and_then(|value| {
                            match deliver(capability, Arrived::Value(sequence, value)) {
                                Verdict::Accepted => Ok(()),
                                verdict => Err(format!("the page refused a value: {verdict:?}")),
                            }
                        });
                        let Err(message) = shown else { continue };
                        self.worker.cancel(id);
                        let failure = CallFailure::new(CallFailureKind::Unavailable, message);
                        if let Some(capability) = self.pending.remove(&id) {
                            deliver(&capability, Arrived::Reply(Reply::Called(Err(failure))));
                        }
                    }
                }
                _ => unreachable!("only application calls use this mailbox"),
            }
        }
    }
}

#[cfg(all(feature = "account", feature = "script"))]
mod account;
#[cfg(all(feature = "account", feature = "script"))]
pub(super) use account::AccountCalls;

#[cfg(all(test, feature = "origin", feature = "script"))]
#[path = "script_tests.rs"]
mod tests;
