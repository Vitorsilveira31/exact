//! Run app.ts beside the packages that it calls, on one thread per window (LLP 1231.000 D29).
//! A call of app.ts can wait for a package while the thread runs other calls.
use super::Gate;
use crate::{
    answer::{Mail, Mailbox},
    worker::QUEUE_CAPACITY,
    Answer,
};
use exact_engine_api::Reply;
use exact_js_ibex::{carrier::LocalCall, IbexAppCarrier};
use exact_module_schema::local::provider_interface;
use exact_plan::{Plan, Value};
use std::{
    collections::{BTreeMap, BTreeSet},
    sync::{mpsc, Arc, Mutex},
    thread,
    time::Duration,
};

/// The keys of the engine count up from zero. A package's answer to app.ts has one with this bit.
const FROM_SCRIPT: u64 = 1 << 63;

enum Message {
    Call(String, Vec<u8>, Answer),
    /// A package has answered.
    Replied,
    Cancelled(u64),
    Closed,
}

pub(super) struct Script {
    send: mpsc::Sender<Message>,
    /// The calls that the engine still waits for.
    live: Arc<Mutex<BTreeSet<u64>>>,
}

impl Script {
    pub fn open(plan: Plan, module: Vec<u8>, gate: Arc<Gate>) -> Result<Self, String> {
        let (send, messages) = mpsc::channel();
        let (ready, started) = mpsc::sync_channel(1);
        let live = Arc::<Mutex<BTreeSet<u64>>>::default();
        let (calls, wake) = (live.clone(), send.clone());
        thread::Builder::new()
            .name("exact-app".into())
            .spawn(move || {
                let opened = IbexAppCarrier::from_plan(plan, module, Default::default());
                let _ = ready.send(opened.as_ref().map(|_| ()).map_err(Clone::clone));
                let Ok(app) = opened else { return };
                let replies = Arc::<Mailbox>::default();
                replies.wake_with(Box::new(move || {
                    let _ = wake.send(Message::Replied);
                }));
                let running = Running {
                    app,
                    gate,
                    replies,
                    live: calls,
                    requests: 0,
                    waiting: BTreeMap::new(),
                    calls: BTreeMap::new(),
                };
                running.serve(&messages);
            })
            .map_err(|e| e.to_string())?;
        started
            .recv()
            .map_err(|_| "The app.ts worker stopped before startup")??;
        Ok(Self { send, live })
    }

    pub fn call(&self, source: &str, args: &[Value], answer: Answer) {
        let mut live = self.live.lock().unwrap();
        if live.len() < QUEUE_CAPACITY {
            live.insert(answer.key());
            let args = Value::List(args.to_vec().into()).to_bytes();
            // A thread that has ended drops the answer, which fails the call.
            let _ = self.send.send(Message::Call(source.into(), args, answer));
            return;
        }
        drop(live);
        answer.give(Err("The application worker is busy".into()));
    }

    pub fn cancel(&self, key: u64) {
        if self.live.lock().unwrap().remove(&key) {
            let _ = self.send.send(Message::Cancelled(key));
        }
    }
}

impl Drop for Script {
    fn drop(&mut self) {
        self.live.lock().unwrap().clear();
        let _ = self.send.send(Message::Closed);
    }
}

struct Running {
    app: IbexAppCarrier,
    gate: Arc<Gate>,
    replies: Arc<Mailbox>,
    live: Arc<Mutex<BTreeSet<u64>>>,
    requests: u64,
    calls: BTreeMap<u64, (Answer, LocalCall)>,
    /// The call and the request that each package call answers.
    waiting: BTreeMap<u64, (u64, u64)>,
}

impl Running {
    fn serve(mut self, messages: &mpsc::Receiver<Message>) {
        while let Some(message) = crate::idle::after_turn(messages, Duration::from_secs(1), || {
            self.app.release_idle_vm();
        }) {
            match message {
                Message::Call(source, args, answer) => {
                    if !self.live.lock().unwrap().contains(&answer.key()) {
                        answer.discard();
                        continue;
                    }
                    let call = self.app.start_local_call(&source, &args);
                    let activated = answer.activated;
                    self.advance(answer, call, activated);
                }
                Message::Replied => self.resume(),
                Message::Cancelled(key) => {
                    if let Some((answer, _)) = self.calls.remove(&key) {
                        answer.discard();
                    }
                    let (gate, waiting) = (&self.gate, &mut self.waiting);
                    waiting.retain(|&package, (call, _)| {
                        let other = *call != key;
                        if !other {
                            gate.cancel(package);
                        }
                        other
                    });
                }
                Message::Closed => {
                    let calls = self.calls.into_values();
                    return calls.for_each(|(answer, _)| answer.discard());
                }
            }
        }
    }

    fn resume(&mut self) {
        for mail in self.replies.take(true) {
            let Mail::Called(package, result) = mail else {
                continue;
            };
            let Some((key, request)) = self.waiting.remove(&package) else {
                continue;
            };
            // The function can have answered without waiting for this package.
            let Some((answer, mut call)) = self.calls.remove(&key) else {
                continue;
            };
            match call.complete_reply(request, result) {
                Ok(()) => self.advance(answer, call, false),
                Err(e) => self.finish(answer, Reply::Called(Err(refused(e)))),
            }
        }
    }

    /// Give the function's value, or send what it asks of packages. A press reaches the calls
    /// that the function makes before it first waits.
    fn advance(&mut self, answer: Answer, mut call: LocalCall, activated: bool) {
        if let Some(reply) = call.take_reply() {
            return self.finish(answer, reply);
        }
        let key = answer.key();
        for request in call.take_requests() {
            self.requests += 1;
            let package = FROM_SCRIPT | self.requests;
            self.waiting.insert(package, (key, request.id));
            let mut reply = Answer::to(package, self.replies.clone());
            reply.activated = activated;
            let args = Value::from_bytes(&request.args);
            let Ok(Value::List(args)) = args else {
                reply.give(Err("Expected a module argument list".into()));
                continue;
            };
            let interface = provider_interface(&request.package);
            let export = self.gate.exports.values().find(|export| {
                export.package == interface && export.operation == request.operation
            });
            if let Some((package, job)) = self.gate.admit(export, &args, reply) {
                self.gate.dispatch(package, job);
            }
        }
        self.calls.insert(key, (answer, call));
    }

    fn finish(&mut self, answer: Answer, reply: Reply) {
        if !self.live.lock().unwrap().remove(&answer.key()) {
            return answer.discard();
        }
        if let Reply::Called(result) = reply {
            answer.complete(result);
        }
    }
}

fn refused(message: String) -> exact_engine_api::CallFailure {
    exact_engine_api::CallFailure::new(exact_engine_api::CallFailureKind::Unavailable, message)
}

#[cfg(test)]
#[path = "script/tests.rs"]
mod tests;
