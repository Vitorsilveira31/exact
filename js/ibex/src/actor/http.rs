//! An actor owns one outstanding exchange. Only owned bytes leave its worker.
use super::{ActorInstance, IbexActorRuntime};
use crate::capsec::{http_headroom, http_options, http_response_js, js_str, wrap_frozen_binding};
use crate::capsec_carriers::{CarrierError, ExactHttpCarrier, HttpResponse, HttpTransport};
use crate::{CapSecResolver, IbexAppCarrier, IbexEngine};
use ibex_bc::CapManifest;
use ibex_value::Value;
use ibex_vm::modules_rt::CapabilityResolver;
use ibex_vm::promise::{alloc_promise, settle_promise, PROMISE_FULFILLED, PROMISE_REJECTED};
use ibex_vm::Vm;
use std::sync::{Arc, Mutex};

type ResultBytes = Result<HttpResponse, CarrierError>;
type SendRequest = Box<dyn FnOnce(Arc<dyn HttpTransport>) -> ResultBytes + Send>;

pub struct FetchReply(ActorInstance, ResultBytes);
pub struct Fetch(ActorInstance, SendRequest);

impl Fetch {
    pub fn send(self, transport: Arc<dyn HttpTransport>) -> FetchReply {
        FetchReply(self.0, (self.1)(transport))
    }
}

#[derive(Default)]
pub(super) struct Exchange {
    root: Option<usize>,
    request: Option<SendRequest>,
    busy: bool,
}

impl Exchange {
    pub(super) fn open(&mut self, vm: &mut Vm) {
        self.root = Some(vm.push_root(Value::UNDEFINED));
    }

    pub(super) fn pending(&self) -> bool {
        self.busy
    }

    fn settle(&mut self, vm: &mut Vm, reply: ResultBytes) {
        let root = self.root.unwrap();
        self.busy = false;
        let result = match reply {
            Ok(response) => http_response_js(vm, response),
            Err(error) => Err(error.into_js_error(vm)),
        };
        let (state, value) = match result {
            Ok(value) => (PROMISE_FULFILLED, value),
            Err(error) => (PROMISE_REJECTED, error),
        };
        let promise = vm.root_at(root).as_ptr().unwrap();
        let _ = settle_promise(vm, promise, state, value);
        vm.roots.handles[root] = Value::UNDEFINED;
    }
}

#[derive(Clone)]
struct Resolver {
    policy: CapSecResolver,
    session: crate::CapSecSession,
    exchange: Arc<Mutex<Exchange>>,
}

impl CapabilityResolver for Resolver {
    fn allows(&self, package: &str, cap: &str) -> bool {
        self.policy.allows(package, cap)
    }

    fn verify_module_load(
        &self,
        bytes: &[u8],
        manifest: Option<&CapManifest>,
    ) -> Result<(), String> {
        self.policy.verify_module_load(bytes, manifest)
    }

    fn resolve(&mut self, vm: &mut Vm, package: &str, cap: &str) -> Result<Value, Value> {
        if cap != "exact:http" || !self.allows(package, cap) {
            return self.policy.resolve(vm, package, cap);
        }
        let package = package.to_owned();
        let session = self.session.clone();
        let exchange = self.exchange.clone();
        let (fetch, _) = vm
            .mint_host_cap(
                "exact:http.fetch",
                Box::new(move |vm, _, args| {
                    let Some(url) = args
                        .first()
                        .and_then(|v| js_str(vm, *v))
                        .map(|s| s.into_owned())
                    else {
                        return Err(vm.make_type_error("fetch requires a URL"));
                    };
                    let Some(options) = args.get(1).filter(|v| v.is_object()) else {
                        return Err(vm.make_type_error(
                            "Use await fetch(url, {method, headers, body}) in dataActor",
                        ));
                    };
                    // Getters may themselves call fetch. Read all fields before claiming the slot.
                    let (method, headers, body) = http_options(vm, *options)?;
                    let mut slot = exchange.lock().unwrap();
                    let Some(root) = slot.root else {
                        return Err(vm.make_type_error("Call fetch inside the actor source"));
                    };
                    if slot.busy {
                        return Err(vm.make_type_error(
                            "Await the pending actor fetch before starting another",
                        ));
                    }
                    let promise =
                        alloc_promise(vm).map_err(|_| vm.make_range_error("out of memory"))?;
                    let promise = Value::from_object(promise);
                    vm.roots.handles[root] = promise;
                    let limit = http_headroom(vm);
                    let session = session.clone();
                    let package = package.clone();
                    slot.busy = true;
                    slot.request = Some(Box::new(move |transport| {
                        ExactHttpCarrier::new(session, transport)
                            .fetch(&package, &url, &method, headers, body, limit)
                    }));
                    Ok(promise)
                }),
            )
            .map_err(|_| vm.make_range_error("capability table exhausted"))?;
        wrap_frozen_binding(vm, &[("fetch", fetch)])
    }
}

pub(super) type Install = fn(&mut IbexEngine, &IbexAppCarrier) -> Option<Arc<Mutex<Exchange>>>;

impl IbexActorRuntime {
    /// Enable only on a worker that dispatches and cancels actor requests.
    pub fn enable_http(&mut self) {
        self.install_http = Some(|engine, app| {
            let session = app.install_http.as_ref()?.session.clone();
            engine.allow_fetch_profile();
            let exchange = Arc::default();
            engine.install_resolver(Resolver {
                policy: CapSecResolver::new(session.clone()),
                session,
                exchange: Arc::clone(&exchange),
            });
            Some(exchange)
        });
    }

    pub fn take_fetch(&self) -> Option<Fetch> {
        let http = self.realm.as_ref()?.http.as_ref()?;
        let request = http.lock().unwrap().request.take()?;
        Some(Fetch(self.instance(), request))
    }

    pub fn complete_fetch(&mut self, reply: FetchReply) {
        if reply.0 == self.instance {
            self.run_local(super::Input::Fetched(Box::new(move |vm, exchange| {
                exchange.settle(vm, reply.1)
            })));
        }
    }
}
