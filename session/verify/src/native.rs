//! Run the app's own TypeScript with a verifier's package model. Each fork, authored
//! example and counterexample starts with the same initial provider state.
use crate::{api::Receipt, Answers, Options, Refusal};
use exact_engine_api::{CallFailure, Reply};
use exact_session::{
    test_driver::{LocalRequest, NativeAnswers},
    Carrying, Issued, ModuleWorker,
};
use std::sync::{Arc, Mutex, Weak};

/// A verifier-owned provider for package calls made by app.ts. Requests and replies use
/// encoded plan values. Providing answers alone does not establish protocol coverage.
pub trait NativeModel: Send {
    fn call(&mut self, request: LocalRequest) -> Result<Vec<u8>, CallFailure>;
    /// Include everything that can affect a future reply.
    fn state_key(&self) -> Vec<u8>;
}

pub(crate) type Open = Arc<dyn Fn() -> Box<dyn NativeModel> + Send + Sync>;

/// Open an independent model for each session. Explicit answers in a test take precedence.
pub fn verify_with_native<M: NativeModel + 'static>(
    app: &std::path::Path,
    options: &Options,
    carrying: Carrying,
    open: impl Fn() -> M + Send + Sync + 'static,
) -> Result<Receipt, Refusal> {
    crate::run(
        app,
        options,
        carrying,
        crate::Provider::Native(Arc::new(move || Box::new(open())), Sessions::default()),
    )
}

type State = Mutex<Box<dyn NativeModel>>;
type Model = Arc<State>;

/// A suite runs one replay at a time. Only the live session owns its model.
#[derive(Clone, Default)]
pub(crate) struct Sessions(Arc<Mutex<Weak<State>>>);

impl Sessions {
    pub fn start(&self, open: &Open) -> NativeAnswers {
        let model = Arc::new(Mutex::new(open()));
        *self.0.lock().unwrap() = Arc::downgrade(&model);
        bind(model)
    }

    pub fn state_key(&self) -> Result<Option<Vec<u8>>, String> {
        let Some(model) = self.0.lock().unwrap().upgrade() else {
            return Ok(None);
        };
        let state = model.lock().map_err(|_| "native model panicked during replay")?.state_key();
        Ok(Some(state))
    }
}

pub(crate) fn bind(model: Model) -> NativeAnswers {
    Box::new(move |request| model.lock().unwrap().call(request))
}

pub(crate) struct Native {
    pub worker: ModuleWorker,
    // A script without imported operations drops its provider on both paths.
    pub model: Weak<State>,
    pub open: Open,
}

impl Answers for Native {
    fn answer(&mut self, _: &str, _: &[u8]) -> Reply {
        unreachable!("app.ts calls have a target")
    }
    fn issued(&mut self, issued: Issued, source: &str, args: &[u8]) -> Option<Reply> {
        (self.worker)(issued, source.to_owned(), args.to_vec())
    }
    fn stateful(&self, _: &str) -> bool {
        true
    }
    fn reads_target(&self) -> bool {
        true
    }
    fn reset(&mut self) {
        if let Some(model) = self.model.upgrade() {
            let fresh = (self.open)();
            let mut state = model.lock().unwrap_or_else(|error| error.into_inner());
            *state = fresh;
            model.clear_poison();
        }
    }
    fn state_key(&self) -> Option<Vec<u8>> {
        Some(self.model.upgrade()?.lock().unwrap().state_key())
    }
}

#[test]
fn native_reset_recovers_after_a_model_panic() {
    struct Fragile(bool);
    impl NativeModel for Fragile {
        fn call(&mut self, _: LocalRequest) -> Result<Vec<u8>, CallFailure> {
            unreachable!()
        }
        fn state_key(&self) -> Vec<u8> {
            assert!(!self.0, "broken fork");
            vec![1]
        }
    }
    let model: Model = Arc::new(Mutex::new(Box::new(Fragile(true))));
    let mut native = Native {
        worker: Box::new(|_, _, _| None),
        model: Arc::downgrade(&model),
        open: Arc::new(|| Box::new(Fragile(false))),
    };
    assert!(std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| native.state_key())).is_err());
    native.reset();
    assert_eq!(native.state_key(), Some(vec![1]));
}
