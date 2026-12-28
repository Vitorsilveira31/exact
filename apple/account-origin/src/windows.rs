//! The engines that an origin shows: one, or one for each window of an app with several
//! (LLP 1172.009.001). Each engine shown is a mount. Mounts are counted for the whole app, so
//! the mount that a view was made for names its window too.
use exact_auth_door::{
    AccountDoor, AccountEngine, Directories, DoorCapability, DoorConfig, Many, One, Phase, Product,
    SharedStore, Windows,
};
use exact_core_engine::ExactApp;
use exact_engine_api::{Engine, Ticket};
use exact_secrets::LeasedBackend;
use exact_store_api::StoreDirectory;
use std::collections::BTreeMap;
use std::sync::Arc;

/// The engine that one window shows.
#[derive(Default)]
pub struct Mount {
    /// The door's generation and phase of the engine that is there, shown or not yet.
    of: Option<(u64, Phase)>,
    /// The engine shown now, counted from 1; 0 while none is.
    pub(crate) id: u64,
}

impl Mount {
    /// Follow the window's engine `of` the door: whether the host mounts the window again. A
    /// partition's engine is shown once its first read `landed`, so the first revision a view
    /// presents of it holds its rows, whatever a refresh or a request waits on. Until then
    /// none is shown, and a view of the engine before it is refused.
    pub(crate) fn follow(
        &mut self,
        of: Option<(u64, Phase)>,
        landed: bool,
        mounts: &mut u64,
    ) -> bool {
        if of == self.of {
            return false;
        }
        if matches!(of, Some((_, Phase::Inside))) && !landed {
            // The engine before may come back, when the partition refuses: a mount of its own.
            self.of = None;
            return std::mem::take(&mut self.id) != 0;
        }
        self.of = of;
        self.id = 0;
        if of.is_some() {
            *mounts += 1;
            self.id = *mounts;
        }
        true
    }
}

/// The windows an origin shows its door in: [`One`] or [`Many`].
pub trait Shows: Windows + Sized + 'static {
    type Mounts: Default;
    /// What names an engine's request. The engines of two windows number theirs alike.
    type Asked: PartialEq;

    /// Open the door from its kept login.
    fn launch<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        config: DoorConfig,
        product: Product,
        store: &'static SharedStore<B>,
        directories: Directories<D>,
        wake: Arc<dyn Fn() + Send + Sync>,
    ) -> Result<AccountDoor<'static, B, D, Self>, String>;

    /// The door opened: open the windows that wait for it.
    fn opened<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        _: &mut AccountDoor<'static, B, D, Self>,
        _: &Self::Mounts,
    ) {
    }

    fn asked(capability: &DoorCapability) -> Self::Asked;

    /// The requests that the engines cancelled since the last call.
    fn cancelled<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &mut AccountDoor<'static, B, D, Self>,
        mounts: &Self::Mounts,
    ) -> Vec<Self::Asked>;

    /// Count a new mount for each window that shows another engine than before, or none:
    /// whether the host mounts again.
    fn follow<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &mut AccountDoor<'static, B, D, Self>,
        mounts: &mut Self::Mounts,
        count: &mut u64,
    ) -> bool;

    /// The engine shown as `mount`; none once another took its place.
    fn shown<'a, B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &'a mut AccountDoor<'static, B, D, Self>,
        mounts: &Self::Mounts,
        mount: u64,
    ) -> Option<&'a mut AccountEngine>;
}

impl Shows for One {
    type Mounts = Mount;
    type Asked = Ticket;

    fn launch<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        config: DoorConfig,
        product: Product,
        store: &'static SharedStore<B>,
        directories: Directories<D>,
        wake: Arc<dyn Fn() + Send + Sync>,
    ) -> Result<AccountDoor<'static, B, D>, String> {
        AccountDoor::launch_in(config, product, store, directories, wake)
    }

    fn asked(capability: &DoorCapability) -> Ticket {
        AccountEngine::info(capability.engine()).ticket
    }

    fn cancelled<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &mut AccountDoor<'static, B, D>,
        _: &Mount,
    ) -> Vec<Ticket> {
        let engine = door.engine();
        engine.map(Engine::take_cancelled).unwrap_or_default()
    }

    fn follow<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &mut AccountDoor<'static, B, D>,
        mount: &mut Mount,
        count: &mut u64,
    ) -> bool {
        let shown = door.engine_ref().is_some();
        let of = shown.then(|| (door.generation(), door.phase()));
        mount.follow(of, door.read_landed(), count)
    }

    fn shown<'a, B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &'a mut AccountDoor<'static, B, D>,
        mounted: &Mount,
        mount: u64,
    ) -> Option<&'a mut AccountEngine> {
        door.engine().filter(|_| mount != 0 && mount == mounted.id)
    }
}

/// The open windows of an app: where each opens, and what it shows.
#[derive(Default)]
pub struct Mounts {
    windows: BTreeMap<u64, (String, Mount)>,
    #[cfg(test)]
    pub(crate) seed: crate::host::tests::Seed,
}

impl Mounts {
    pub(crate) fn open(&mut self, id: u64, url: &str) {
        self.windows.insert(id, (url.into(), Mount::default()));
    }

    pub(crate) fn close(&mut self, id: u64) {
        self.windows.remove(&id);
    }

    pub(crate) fn ids(&self) -> Vec<u64> {
        self.windows.keys().copied().collect()
    }

    pub(crate) fn mount(&self, id: u64) -> u64 {
        self.windows.get(&id).map_or(0, |(_, mount)| mount.id)
    }
}

impl Shows for Many {
    type Mounts = Mounts;
    type Asked = (u64, Ticket);

    fn launch<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        config: DoorConfig,
        product: Product,
        store: &'static SharedStore<B>,
        directories: Directories<D>,
        wake: Arc<dyn Fn() + Send + Sync>,
    ) -> Result<AccountDoor<'static, B, D, Self>, String> {
        let app = ExactApp::new(AccountEngine::running_plan(&config.envelope)?);
        let windows = Many::new(app, product.window_opener());
        AccountDoor::open_windows(config, store, directories, windows, wake)
    }

    fn opened<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &mut AccountDoor<'static, B, D, Self>,
        mounts: &Mounts,
    ) {
        for (&id, (url, _)) in &mounts.windows {
            door.open_window(id, url);
        }
    }

    fn asked(capability: &DoorCapability) -> (u64, Ticket) {
        (capability.window(), One::asked(capability))
    }

    fn cancelled<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &mut AccountDoor<'static, B, D, Self>,
        mounts: &Mounts,
    ) -> Vec<(u64, Ticket)> {
        let mut cancelled = Vec::new();
        for &id in mounts.windows.keys() {
            if let Some(engine) = door.window_mut(id) {
                cancelled.extend(engine.take_cancelled().into_iter().map(|t| (id, t)));
            }
        }
        #[cfg(test)]
        if mounts.seed == crate::host::tests::Seed::ByTicket {
            let every = mounts.windows.keys();
            let every = every.flat_map(|&id| cancelled.iter().map(move |(_, t)| (id, *t)));
            return every.collect();
        }
        cancelled
    }

    fn follow<B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &mut AccountDoor<'static, B, D, Self>,
        mounts: &mut Mounts,
        count: &mut u64,
    ) -> bool {
        let (of, mut changed) = ((door.generation(), door.phase()), false);
        for (&id, (_, mount)) in &mut mounts.windows {
            let open = !door.leaving() && door.window(id).is_some();
            let of = open.then_some(of);
            #[cfg(test)]
            if mounts.seed == crate::host::tests::Seed::LeavesOneOut && of.is_none() && id != 3 {
                continue;
            }
            changed |= mount.follow(of, door.window_read_landed(id), count);
        }
        changed
    }

    fn shown<'a, B: LeasedBackend + 'static, D: StoreDirectory + 'static>(
        door: &'a mut AccountDoor<'static, B, D, Self>,
        mounts: &Mounts,
        mount: u64,
    ) -> Option<&'a mut AccountEngine> {
        let mut windows = mounts.windows.iter();
        let (&id, _) = windows.find(|(_, (_, shown))| mount != 0 && shown.id == mount)?;
        door.window_mut(id)
    }
}
