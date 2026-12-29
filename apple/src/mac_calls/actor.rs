//! Retain the original caller for each ticket. A provider operation belongs
//! to the instance even when navigation revokes the first caller.
use super::{
    modules::Dispatch, Answers, Batch, Call, CallFailure, CallFailureKind, Reply, Runtime, Ticket,
};
use crate::app_modules::ModuleResult;
use exact_js_api::{ActorIdentity, EngineConfig, ExecutionMode};
use exact_js_ibex::{
    actor::{
        sockets::{SocketEvent, SocketRequest},
        ActorInstance, ActorOperation, ActorTicket,
    },
    IbexActorRuntime, IbexAppCarrier,
};
use sha2::{Digest, Sha256};
use std::collections::BTreeMap;
use std::sync::{
    atomic::{AtomicU64, Ordering},
    mpsc::{Receiver, RecvTimeoutError, Sender},
    Arc,
};
use std::time::Duration;

/// Retain only the epoch of outgoing actor calls. A reply can already be in
/// the receiver when the host resets navigation or another reply triggers a reset.
pub(super) struct Issued {
    sources: Sources,
    epochs: BTreeMap<u64, (u64, &'static str)>,
}

/// The sources that share the actor, as the build recorded them: one name a line.
#[derive(Clone, Copy)]
pub(super) struct Sources(pub &'static str);

impl Sources {
    pub fn find(self, source: &str) -> Option<&'static str> {
        self.0.lines().find(|name| *name == source)
    }
}

impl Issued {
    pub fn new(sources: Sources) -> Self {
        Self {
            sources,
            epochs: BTreeMap::new(),
        }
    }

    pub fn record(&mut self, calls: &Batch, epoch: u64) {
        for call in calls {
            if let Some(name) = self.sources.find(&call.source) {
                self.epochs
                    .insert(call.capability.info().ticket, (epoch, name));
            }
        }
    }

    pub fn settle(&mut self, ticket: u64, epoch: u64, reply: Reply) -> Reply {
        match self.epochs.remove(&ticket) {
            Some((issued, name)) if issued != epoch => {
                Runtime::unavailable(&format!("{name}: [js:retired]"))
            }
            _ => reply,
        }
    }
}

#[derive(Default, Clone)]
pub(super) struct Scope {
    pub epoch: u64,
    generation: Arc<AtomicU64>,
    #[cfg(any(exact_app_http, test))]
    http: Arc<std::sync::Mutex<Vec<std::sync::Weak<HttpCalls<()>>>>>,
}

impl Scope {
    pub fn advance(&mut self, epoch: u64) {
        self.invalidate();
        *self = Self {
            epoch,
            ..Self::default()
        };
    }

    pub fn invalidate(&self) {
        self.generation.fetch_add(1, Ordering::AcqRel);
        #[cfg(any(exact_app_http, test))]
        for owner in self.http.lock().unwrap().drain(..) {
            if let Some(owner) = owner.upgrade() {
                owner.retain(|_| false);
            }
        }
    }

    pub fn capture(&self) -> Lease {
        Lease(self.clone(), self.generation.load(Ordering::Acquire))
    }
}

#[derive(Clone)]
pub(crate) struct Lease(Scope, u64);

impl Lease {
    // A refresh can serve several callers. Give it its own cancellation table so
    // retiring one caller cannot interrupt another or cancel the next exchange.
    #[cfg(any(exact_app_http, test))]
    pub(super) fn http_owner(&self) -> Option<Arc<HttpCalls<()>>> {
        let mut owners = self.0.http.lock().unwrap();
        if !self.current() {
            return None;
        }
        let owner = Arc::new(HttpCalls::default());
        owner.issue(0, ());
        owners.retain(|owner| owner.strong_count() > 0);
        owners.push(Arc::downgrade(&owner));
        Some(owner)
    }

    pub fn live(&self, epoch: u64) -> bool {
        self.0.epoch == epoch && self.current()
    }

    pub fn current(&self) -> bool {
        self.0.generation.load(Ordering::Acquire) == self.1
    }
}

/// The declared sources of a session in one realm. No VM is allocated until the first call.
pub(super) struct Actor {
    pub sources: Sources,
    scope: Scope,
    pub vm: IbexActorRuntime,
    digest: [u8; 32],
    #[cfg(any(exact_app_http, test))]
    http: Option<super::url_session::Sender<()>>,
    #[cfg(any(exact_app_socket, test))]
    pub(super) sockets: super::sockets::Sockets,
    /// What happens outside the worker comes back to it here.
    requests: Sender<super::Request>,
    pub(super) calls: BTreeMap<u64, (ActorTicket, Ticket, String)>,
    /// The last call that started. A timer and a socket work for it.
    caller: Option<(Ticket, Lease)>,
}

impl Actor {
    pub fn new(
        sources: Sources,
        scope: Scope,
        bytes: &[u8],
        requests: Sender<super::Request>,
    ) -> Result<Self, String> {
        let vm = IbexActorRuntime::new(
            EngineConfig::default(),
            scope.epoch,
            ExecutionMode::StatefulActor,
            [],
        )
        .map_err(|e| e.to_string())?;
        Ok(Self {
            sources,
            scope,
            vm,
            digest: Sha256::digest(bytes).into(),
            calls: BTreeMap::new(),
            caller: None,
            #[cfg(any(exact_app_http, test))]
            http: None,
            #[cfg(any(exact_app_socket, test))]
            sockets: Default::default(),
            requests,
        })
    }

    pub fn reset(&mut self, scope: Scope) -> Answers {
        self.vm.retire();
        self.scope = scope;
        self.answers()
    }

    pub fn start(
        &mut self,
        app: &IbexAppCarrier,
        call: Call<Ticket>,
        lease: &Lease,
        dispatch: &Sender<Dispatch>,
    ) -> Answers {
        let cap = call.capability;
        if !lease.current() || !Arc::ptr_eq(&lease.0.generation, &self.scope.generation) {
            return vec![(
                cap,
                Runtime::unavailable(&format!("{}: [js:retired]", call.source)),
            )];
        }
        let info = cap.info();
        #[cfg(any(exact_app_http, test))]
        if self.http.is_some() && info.kind() != exact_engine_api::Kind::OneShot {
            return vec![(
                cap,
                Runtime::unavailable("Use a one-shot call for actor HTTP"),
            )];
        }
        self.vm.bind(ActorIdentity {
            session: info.session,
            account_partition_epoch: self.scope.epoch,
            bytecode_digest: self.digest,
            runtime_generation: info.generation,
        });
        self.caller = Some((cap.clone(), lease.clone()));
        let token = self.vm.instance();
        let result = self
            .vm
            .start_local_call(&token, app, &call.source, &call.args);
        match result {
            Ok(ticket) => {
                self.calls
                    .insert(ticket.id, (ticket, cap.clone(), call.source));
            }
            Err(error) => {
                let mut answers = self.drain(token, cap.clone(), lease, dispatch).0;
                answers.push((cap, Reply::Called(Err(error.to_call_failure(&call.source)))));
                return answers;
            }
        }
        self.drain(token, cap, lease, dispatch).0
    }

    /// The next request, or a timer that is due while none waits.
    pub fn next(&self, requests: &Receiver<super::Request>) -> Option<super::Request> {
        let Some(wait) = self.vm.next_timer_ms() else {
            return requests.recv().ok();
        };
        match requests.recv_timeout(Duration::from_secs_f64(wait / 1000.)) {
            Err(RecvTimeoutError::Timeout) => Some(super::Request::Timer),
            request => request.ok(),
        }
    }

    pub fn timer(&mut self, dispatch: &Sender<Dispatch>) -> (Answers, bool) {
        self.turn(dispatch, IbexActorRuntime::run_timer)
    }

    pub fn socket(
        &mut self,
        id: u64,
        event: SocketEvent,
        dispatch: &Sender<Dispatch>,
    ) -> (Answers, bool) {
        #[cfg(any(exact_app_socket, test))]
        let read = matches!(event, SocketEvent::Message(_));
        #[cfg(any(exact_app_socket, test))]
        if matches!(event, SocketEvent::Closed { .. } | SocketEvent::Failed(_)) {
            self.sockets.ended(id);
        }
        let answers = self.turn(dispatch, |vm| vm.hear_socket(id, event));
        #[cfg(any(exact_app_socket, test))]
        if read {
            self.sockets.read(id);
        }
        answers
    }

    /// Run a turn that no call asked for, unless navigation has retired the actor.
    fn turn(
        &mut self,
        dispatch: &Sender<Dispatch>,
        run: impl FnOnce(&mut IbexActorRuntime) -> Option<ActorInstance>,
    ) -> (Answers, bool) {
        let Some((cap, lease)) = self.caller.clone().filter(|(_, lease)| lease.current()) else {
            self.vm.retire();
            return (self.answers(), false);
        };
        match run(&mut self.vm) {
            Some(token) => self.drain(token, cap, &lease, dispatch),
            None => (vec![], false),
        }
    }

    pub fn complete(
        &mut self,
        (op, lease, cap): (ActorOperation, Lease, Ticket),
        result: Option<ModuleResult>,
        dispatch: &Sender<Dispatch>,
    ) -> Answers {
        if !lease.current() {
            return vec![];
        }
        let token = self.vm.instance();
        let reply = result.unwrap_or_else(|| {
            Err(CallFailure::new(
                CallFailureKind::Unavailable,
                "module operation cancelled",
            ))
        });
        self.vm.complete_reply(&op, reply);
        self.drain(token, cap, &lease, dispatch).0
    }

    pub(super) fn drain(
        &mut self,
        token: ActorInstance,
        cap: Ticket,
        lease: &Lease,
        dispatch: &Sender<Dispatch>,
    ) -> (Answers, bool) {
        let mut dispatched = false;
        for (op, request) in self.vm.take_requests() {
            if dispatch
                .send(Dispatch {
                    capability: cap.clone(),
                    request,
                    actor: Some((op, lease.clone())),
                })
                .is_err()
            {
                self.vm.retire();
                break;
            }
            dispatched = true;
        }
        #[cfg(any(exact_app_http, test))]
        while let Some(fetch) = self.vm.take_fetch() {
            if self.send(fetch, lease.clone(), cap.clone()).is_err() {
                self.vm.retire();
            }
        }
        if self.vm.instance() != token {
            self.scope.invalidate();
        }
        (self.answers(), dispatched)
    }

    pub fn answers(&mut self) -> Answers {
        for (instance, error) in self.vm.take_diagnostics() {
            eprintln!("dataActor {:?}: {error}", instance.identity());
        }
        let mut answers = Vec::new();
        for (ticket, reply) in self.vm.take_replies() {
            let accepted = self.calls.entry(ticket.id);
            if let std::collections::btree_map::Entry::Occupied(entry) = accepted {
                if entry.get().0 == ticket {
                    answers.push((entry.remove().1, reply));
                    continue;
                }
            }
            self.scope.invalidate();
            self.vm.retire();
            self.vm.take_replies();
            answers.extend(std::mem::take(&mut self.calls).into_values().map(
                |(_, cap, source)| {
                    let message = format!("{source}: invalid actor ticket");
                    (cap, Runtime::unavailable(&message))
                },
            ));
            break;
        }
        // After everything that can retire the actor, which closes its sockets.
        for (id, request) in self.vm.take_sockets() {
            #[cfg(any(exact_app_socket, test))]
            if self.sockets.ask(id, &request, &self.requests) {
                continue;
            }
            if let SocketRequest::Open { .. } = request {
                let why = "This build has no WebSocket. Build and install the app again";
                let failed = super::Request::Socket(id, SocketEvent::Failed(why.into()));
                let _ = self.requests.send(failed);
            }
        }
        answers
    }
}

#[cfg(any(exact_app_http, test))]
use exact_js_ibex::{
    actor::http::{Fetch, FetchReply},
    capsec_carriers::HttpCalls,
};

#[cfg(any(exact_app_http, test))]
impl Actor {
    pub fn configure_http(&mut self, sender: &super::url_session::Sender<Ticket>) {
        self.vm.enable_http();
        self.http = Some(sender.owned_by(Default::default()));
    }

    fn send(&self, fetch: Fetch, lease: Lease, cap: Ticket) -> std::io::Result<()> {
        let mut sender = self.http.clone().unwrap();
        let resume = self.requests.clone();
        // A reset can end the lease while the turn runs. The error retires the VM.
        let owner = lease.http_owner().ok_or(std::io::ErrorKind::Interrupted)?;
        sender.owner = Arc::downgrade(&owner);
        std::thread::Builder::new()
            .name("exact.actor.http".into())
            .spawn(move || {
                fetch.dispatch(Arc::new(sender), owner, |reply| {
                    let _ = resume.send(super::Request::Fetched(reply, lease.clone(), cap.clone()));
                });
            })?;
        Ok(())
    }

    pub fn fetched(
        &mut self,
        reply: FetchReply,
        lease: Lease,
        cap: Ticket,
        dispatch: &Sender<Dispatch>,
    ) -> Answers {
        if !lease.current() {
            return vec![];
        }
        let token = self.vm.instance();
        self.vm.complete_fetch(reply);
        self.drain(token, cap, &lease, dispatch).0
    }
}
