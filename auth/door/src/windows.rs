//! Who shows the login (LLP 1172.009.001 §3, §4): [`One`] window, or [`Many`] of an app, each
//! with its own engine. A product with one window links nothing of the other.
use crate::fence::Engine;
use crate::{AccountEngine, Opener};
use exact_core_engine::ExactApp;
use exact_engine_api::Engine as _;
use exact_engine_origin::{Capability, RootSettings, SelectedCollection};
use exact_origin_home::Home;
use exact_origin_start::{Collection, Launched};
use exact_plan::{Plan, SlotsId, Value};
use exact_plan_observe::{restore, save};
use std::{
    collections::BTreeMap,
    rc::Rc,
    sync::{Arc, Mutex},
};

/// Selects the account's collection from its envelope again, once for each engine.
pub type Select<'a> = &'a dyn Fn() -> Result<SelectedCollection, String>;

/// The window whose engine released `capability`: the engine's session.
pub(crate) fn asking(capability: &Capability) -> u64 {
    AccountEngine::info(capability).session
}

/// The engines that show one login.
pub trait Engines {
    /// The engine that released `capability`; none once its window closed.
    fn asked(&mut self, capability: &Capability) -> Option<&mut AccountEngine>;
    fn each(&mut self, call: impl FnMut(&mut AccountEngine));
}

impl Engines for AccountEngine {
    fn asked(&mut self, _: &Capability) -> Option<&mut AccountEngine> {
        Some(self)
    }
    fn each(&mut self, mut call: impl FnMut(&mut AccountEngine)) {
        call(self)
    }
}

impl Engines for Engine {
    fn asked(&mut self, _: &Capability) -> Option<&mut AccountEngine> {
        Some(&mut self.0)
    }
    fn each(&mut self, mut call: impl FnMut(&mut AccountEngine)) {
        call(&mut self.0)
    }
}

impl Engines for Home<Engine> {
    fn asked(&mut self, capability: &Capability) -> Option<&mut AccountEngine> {
        Some(&mut self.engine(asking(capability))?.0)
    }
    fn each(&mut self, mut call: impl FnMut(&mut AccountEngine)) {
        Home::each(self, |engine| call(&mut engine.0))
    }
}

impl Engines for BTreeMap<u64, AccountEngine> {
    fn asked(&mut self, capability: &Capability) -> Option<&mut AccountEngine> {
        self.get_mut(&asking(capability))
    }
    fn each(&mut self, call: impl FnMut(&mut AccountEngine)) {
        self.values_mut().for_each(call)
    }
}

#[cfg(exact_root_settings)]
pub(crate) type OpenSettings = fn(&str) -> Arc<dyn RootSettings>;

/// An account's partition as an engine opens over it: the account, and its kept answers.
pub struct Account<'a> {
    pub key: &'a str,
    pub kept: &'a [u8],
    #[cfg(exact_root_settings)]
    pub(crate) settings: Option<OpenSettings>,
}

/// The windows of an app that shows a login, and how each gets its engine.
pub trait Windows {
    /// The engines over the account's partition, and those outside any.
    type Inside: Engines + Collection + 'static;
    type Outside: Engines;
    /// Whether a change of login takes every window's view out before it is answered.
    const LEAVES_FIRST: bool;

    /// Whether no window is open.
    fn vacant(&self) -> bool;
    /// The engines a started partition begins with.
    fn start(
        &self,
    ) -> impl FnOnce(Launched, SelectedCollection) -> Result<Self::Inside, String> + 'static;
    /// Open each window over the partition that has no engine open there yet.
    fn inside(
        &self,
        engines: &mut Self::Inside,
        select: Select<'_>,
        account: &Account<'_>,
    ) -> Result<(), String>;
    /// An engine for each window outside any partition.
    fn outside(&self, select: Select<'_>) -> Result<Self::Outside, String>;
    /// Another login follows: what the windows shared under the one before ends with it.
    fn renew(&mut self) {}
    /// Let each window take what another one saved of the app's persisted state.
    fn share(_: &mut impl Engines) {}
}

/// What a partition's writer answers the engines over it by.
pub type Asked<W> = <<W as Windows>::Inside as Collection>::Capability;

/// The engine of an app with one window.
pub struct One {
    pub(crate) opener: Opener,
    pub(crate) url: String,
}

/// Outside any partition an engine runs at epoch 0.
fn unlaunched(selection: &SelectedCollection) -> Launched {
    Launched {
        app_id: selection.plan().plan().app_id.clone(),
        epoch: 0,
    }
}

impl Windows for One {
    type Inside = Engine;
    type Outside = AccountEngine;
    const LEAVES_FIRST: bool = false;

    fn vacant(&self) -> bool {
        false
    }

    fn start(
        &self,
    ) -> impl FnOnce(Launched, SelectedCollection) -> Result<Engine, String> + 'static {
        let opener = self.opener.clone();
        move |launched, selection| opener(selection, launched).map(Engine)
    }

    fn inside(
        &self,
        engine: &mut Engine,
        _: Select<'_>,
        account: &Account<'_>,
    ) -> Result<(), String> {
        #[cfg(exact_root_settings)]
        if let Some(store) = account.settings {
            engine.0.set_root_settings(store(account.key));
        }
        let opened = (engine.0).open_kept_for_account(&self.url, account.key, account.kept);
        opened.map(drop).map_err(|why| format!("{why:?}"))
    }

    fn outside(&self, select: Select<'_>) -> Result<AccountEngine, String> {
        let selection = select()?;
        let launched = unlaunched(&selection);
        let mut engine = (self.opener)(selection, launched)?;
        engine.open(&self.url).map_err(|why| format!("{why:?}"))?;
        Ok(engine)
    }
}

/// [`Opener`], given the window's session id.
pub type WindowOpener =
    Rc<dyn Fn(u64, SelectedCollection, Launched) -> Result<AccountEngine, String>>;

/// The persisted states of the root component under one login, in the text that a host saves.
/// They are not kept for the next launch: preferences belong to the app, and would show one
/// account's values to the next.
#[derive(Default)]
struct Settings(Mutex<BTreeMap<u32, String>>);

impl RootSettings for Settings {
    fn load(&self, plan: &Plan, id: SlotsId) -> Option<Value> {
        let saved = self.0.lock().unwrap();
        restore(plan, plan.slot(id).ty, saved.get(&id.0)?.as_bytes())
    }

    fn save(&self, plan: &Plan, id: SlotsId, value: &Value) {
        if let Some(text) = save(plan, plan.slot(id).ty, value) {
            self.0.lock().unwrap().insert(id.0, text);
        }
    }
}

/// What the engines of an app's windows are made with.
#[derive(Clone)]
struct Shared {
    /// Its open windows are registered with it, so the home can wake the host for each.
    app: Arc<ExactApp>,
    opener: WindowOpener,
    /// What the windows save while the login's partition is open.
    inside: Arc<Settings>,
    /// What they save with no partition open. The login can be locked then, and a locked app
    /// shows nothing of it.
    outside: Arc<Settings>,
}

/// The engines of an app with several windows, which share one [`Home`] over a partition.
pub struct Many {
    shared: Shared,
    /// The open windows, and where each opens.
    pub(crate) open: BTreeMap<u64, String>,
}

impl Many {
    /// The windows of `app`, with none open yet.
    pub fn new(app: Arc<ExactApp>, opener: WindowOpener) -> Self {
        Self {
            shared: Shared {
                app,
                opener,
                inside: Default::default(),
                outside: Default::default(),
            },
            open: BTreeMap::new(),
        }
    }

    pub(crate) fn app(&self) -> &ExactApp {
        &self.shared.app
    }

    pub(crate) fn one_outside(
        &self,
        id: u64,
        url: &str,
        select: Select<'_>,
    ) -> Result<AccountEngine, String> {
        let selection = select()?;
        let launched = unlaunched(&selection);
        let shared = &self.shared;
        let mut engine = (shared.opener)(id, selection, launched)?;
        engine.share_settings(shared.app.clone(), shared.outside.clone());
        engine.open(url).map_err(|why| format!("{why:?}"))?;
        Ok(engine)
    }
}

impl Windows for Many {
    type Inside = Home<Engine>;
    type Outside = BTreeMap<u64, AccountEngine>;
    const LEAVES_FIRST: bool = true;

    fn vacant(&self) -> bool {
        self.open.is_empty()
    }

    fn start(
        &self,
    ) -> impl FnOnce(Launched, SelectedCollection) -> Result<Home<Engine>, String> + 'static {
        let shared = self.shared.clone();
        // The start asks one engine to open the collection; the others join it after.
        let first = self.open.keys().next().copied();
        move |launched, selection| {
            let mut home = Home::new(shared.app.clone(), selection.plan(), launched.epoch)?;
            let first = first.ok_or("no window is open")?;
            let engine = (shared.opener)(first, selection, launched)?;
            home.attach(first, Engine(engine));
            Ok(home)
        }
    }

    fn inside(
        &self,
        home: &mut Home<Engine>,
        select: Select<'_>,
        account: &Account<'_>,
    ) -> Result<(), String> {
        // The window that the partition started with may have closed since.
        let open = |id: &u64| self.open.contains_key(id);
        for closed in home.windows().filter(|id| !open(id)).collect::<Vec<_>>() {
            home.close(closed);
        }
        let mut opened = Ok(());
        for (&id, url) in &self.open {
            if home.window(id).is_none() {
                let selection = select()?;
                let app_id = selection.plan().plan().app_id.clone();
                let epoch = home.epoch();
                let launched = Launched { app_id, epoch };
                let shared = &self.shared;
                let engine = (shared.opener)(id, selection, launched)?;
                home.attach(id, Engine(engine));
            }
            let waiting = home.engine(id).filter(|engine| !engine.0.is_open());
            if let Some(engine) = waiting {
                let shared = &self.shared;
                let settings: Arc<dyn RootSettings> = shared.inside.clone();
                #[cfg(exact_root_settings)]
                let settings = account.settings.map_or(settings, |open| open(account.key));
                engine.0.share_settings(shared.app.clone(), settings);
                let open = engine
                    .0
                    .open_kept_for_account(url, account.key, account.kept);
                opened = opened.and(open.map(drop).map_err(|why| format!("{why:?}")));
            }
        }
        opened
    }

    fn outside(&self, select: Select<'_>) -> Result<Self::Outside, String> {
        let windows = self.open.iter();
        windows
            .map(|(&id, url)| Ok((id, self.one_outside(id, url, select)?)))
            .collect()
    }

    fn renew(&mut self) {
        self.shared.inside = Default::default();
        self.shared.outside = Default::default();
    }

    fn share(engines: &mut impl Engines) {
        engines.each(AccountEngine::take_shared_settings);
    }
}

#[cfg(test)]
pub(crate) mod tests;
