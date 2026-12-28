//! A persisted root state saved by one window reaches the app's other windows
//! (`LLP 1172.009` E7). Each window keeps its own store handle. The shared
//! `ExactApp` orders the saves and tells the other windows which slots to read again.

use crate::app::ExactApp;
use exact_core_plan::RootSettings;
use exact_engine_api::Verdict;
use exact_plan::{Plan, SlotsId, Value};
use std::collections::BTreeMap;
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

/// The saves of one app's windows, in the order the store took them.
#[derive(Default)]
pub(crate) struct Saves {
    epoch: AtomicU64,
    /// For each persisted root slot, the epoch and session of its last save.
    last: Mutex<BTreeMap<u32, (u64, u64)>>,
}

/// One window's handle on the store its app shares.
pub(crate) struct Shared {
    store: Arc<dyn RootSettings>,
    app: Arc<ExactApp>,
    session: u64,
    /// The epoch this window has read the other windows' saves up to.
    seen: AtomicU64,
    /// Slots this window is taking from the store. Their turn saves nothing.
    adopting: Mutex<Vec<SlotsId>>,
    /// This window took a value, and its host has not heard of it yet.
    pub(crate) adopted: AtomicBool,
}

impl RootSettings for Shared {
    fn load(&self, plan: &Plan, id: SlotsId) -> Option<Value> {
        self.store.load(plan, id)
    }

    fn save(&self, plan: &Plan, id: SlotsId, value: &Value) {
        self.record(id, || self.store.save(plan, id, value));
    }

    #[cfg(not(exact_core_product))]
    fn forget(&self, plan: &Plan, id: SlotsId, initial: &Value) {
        self.record(id, || self.store.forget(plan, id, initial));
    }
}

impl Shared {
    // Saves run one at a time, so the last one recorded is the value the store holds.
    fn record(&self, id: SlotsId, write: impl FnOnce()) {
        if self.adopting.lock().unwrap().contains(&id) {
            return;
        }
        let saves = &self.app.saves;
        {
            let mut last = saves.last.lock().unwrap();
            write();
            let epoch = saves.epoch.load(Ordering::Relaxed) + 1;
            last.insert(id.0, (epoch, self.session));
            saves.epoch.store(epoch, Ordering::Release);
        }
        self.app.wake_siblings(self.session);
    }
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    crate::CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Share the root settings in `store` with the other windows of `app`, before the first
    /// open. This is for a host that registers its windows with `app` and ends their login by
    /// itself: unlike [`Self::attach_app`], it does not join the app's navigation fence.
    pub fn share_settings(&mut self, app: Arc<ExactApp>, store: Arc<dyn RootSettings>) {
        self.admitted.set_root_settings(store);
        self.share_root_settings(app);
    }

    /// Route this window's saves through `app`. The store is installed first, and the
    /// session opens afterwards.
    pub(crate) fn share_root_settings(&mut self, app: Arc<ExactApp>) {
        let store = match self.shared_settings.take() {
            Some(previous) => previous.store.clone(),
            None => match self.admitted.root_settings() {
                Some(store) => store.clone(),
                None => return,
            },
        };
        let shared = Arc::new(Shared {
            store,
            seen: AtomicU64::new(app.saves.epoch.load(Ordering::Acquire)),
            app,
            session: self.view.scene.session(),
            adopting: Mutex::default(),
            adopted: AtomicBool::default(),
        });
        self.admitted.set_root_settings(shared.clone());
        self.shared_settings = Some(shared);
    }

    /// Read again each slot another window saved, and settle the values that
    /// differ in one turn. An absent or invalid stored value and a refused
    /// turn leave this window's value alone. The store gives the
    /// initial value of a forgotten one, so an absent value is a save it did not keep.
    pub(crate) fn adopt_saved_settings(&mut self) {
        let Some(shared) = &self.shared_settings else {
            return;
        };
        let (saves, seen) = (&shared.app.saves, shared.seen.load(Ordering::Relaxed));
        if saves.epoch.load(Ordering::Acquire) == seen {
            return;
        }
        let slots: Vec<SlotsId> = {
            let last = saves.last.lock().unwrap();
            // A refused turn is not tried again: the same values would be
            // refused before every input. The slot's next save offers it again.
            let epoch = saves.epoch.load(Ordering::Relaxed);
            shared.seen.store(epoch, Ordering::Relaxed);
            last.iter()
                .filter(|(_, &(epoch, by))| epoch > seen && by != shared.session)
                .map(|(&slot, _)| SlotsId(slot))
                .collect()
        };
        // A session that has not opened reads the store when it boots.
        let Some(session) = self.session.as_ref() else {
            return;
        };
        let plan = &self.plan;
        let writes: Vec<(SlotsId, Value)> = slots
            .into_iter()
            .filter_map(|id| {
                let value = shared.store.load(plan, id)?;
                // A chosen language holds when the system's changes, even if both name one table.
                let differs = session.slot(id) != Some(&value) || plan.locale == Some(id);
                (value.conforms(plan, plan.slot(id).ty) && differs).then_some((id, value))
            })
            .collect();
        if writes.is_empty() {
            return;
        }
        let shared = shared.clone();
        *shared.adopting.lock().unwrap() = writes.iter().map(|(id, _)| *id).collect();
        #[cfg(any(exact_native, exact_engine_development))]
        self.start_password_turn();
        let session = self.session.as_mut().expect("open session");
        let settled = session.write_slots(writes, Vec::new());
        shared.adopting.lock().unwrap().clear();
        if self.record_root_state(settled) == Verdict::Accepted {
            shared.adopted.store(true, Ordering::Relaxed);
        }
    }
}
