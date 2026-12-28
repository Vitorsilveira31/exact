//! The records an app keeps on the device (LLP 1172.026.006 §9).
//!
//! The owner thread runs the collection's engine, and `exact.partition` opens, reads and syncs
//! the store. A session of any other app holds the core engine alone.

use crate::core_engine::CoreEngine;
use crate::window::AndroidApp;
use exact_collection_door::{CollectionReply, CollectionWork, Collections};
use exact_engine_api::{Engine, Event, KeptAnswers, Refusal, StyledPlatform, Verdict, Viewport};
use exact_engine_origin::{Collecting, CollectionCapability, CollectionLinks, Origin};
use exact_origin_start::{Collection, ProductLinks, Progress, StartRefused, Started, Why};
use exact_origin_state::Draws;
use exact_partition_writer::{ProjectedOrigin, Refused};
use exact_plan::collection::{Admission, CollectionPlan};
use exact_store_file_host::{collection_partition, NativeDirectory};
use std::ops::{Deref, DerefMut};
use std::path::{Path, PathBuf};
use std::rc::Rc;
use std::sync::{mpsc, Arc};
use std::time::{Duration, Instant};

/// How long a start or an end waits for the store.
const LIMIT: Duration = Duration::from_secs(10);
/// How long a start waits for the last window to close the store.
const PATIENCE: Duration = Duration::from_secs(1);

/// The declaration of the app's collection, and the folder of its records.
pub(crate) struct Kept {
    envelope: Vec<u8>,
    path: PathBuf,
}

impl AndroidApp {
    /// Keep the collection of `envelope` in `files`, the app's own folder. Bind it before the
    /// first window opens.
    pub fn keep_collection(&self, envelope: &[u8], files: &Path) -> Result<(), String> {
        let plan = CollectionPlan::decode(envelope, Admission::Open).map_err(|e| e.to_string())?;
        if plan.plan().encode() != self.app.plan().encode() {
            return Err("app.collection is of another app.plan. Rebuild the APK.".into());
        }
        self.collection.get_or_init(|| {
            Arc::new(Kept {
                envelope: envelope.into(),
                path: files.join("exact").join(&plan.plan().app_id),
            })
        });
        Ok(())
    }
}

/// The core engine, alone or below the engine of a collection.
#[allow(clippy::large_enum_variant)]
pub(crate) enum ActiveEngine {
    Core(CoreEngine),
    Kept(Box<Device>),
}

pub(crate) struct Device {
    started: Started<Local>,
    /// The first turn that the collection has not settled.
    unsettled: u64,
}

impl From<CoreEngine> for ActiveEngine {
    fn from(engine: CoreEngine) -> Self {
        Self::Core(engine)
    }
}

impl Deref for ActiveEngine {
    type Target = CoreEngine;
    fn deref(&self) -> &CoreEngine {
        match self {
            Self::Core(engine) => engine,
            Self::Kept(device) => device.started.engine.0.engine(),
        }
    }
}

impl DerefMut for ActiveEngine {
    fn deref_mut(&mut self) -> &mut CoreEngine {
        match self {
            Self::Core(engine) => engine,
            Self::Kept(device) => device.started.engine.0.engine_mut(),
        }
    }
}

/// These hide the core engine's own, so that each turn is settled before the next one.
impl ActiveEngine {
    pub(crate) fn run(&mut self) -> Verdict {
        self.settle();
        let verdict = Engine::run(&mut **self);
        self.settle();
        verdict
    }

    pub(crate) fn post(&mut self, event: Event) -> Verdict {
        match self {
            Self::Core(engine) => engine.post(event),
            Self::Kept(device) => device.started.engine.0.post(event),
        }
    }

    pub(crate) fn open(&mut self, url: &str) -> Result<String, Refusal> {
        self.settle();
        match self {
            Self::Core(engine) => engine.open(url),
            Self::Kept(device) => {
                let opened = device.started.engine.0.open(url);
                device.settled();
                opened
            }
        }
    }

    pub(crate) fn open_kept(&mut self, url: &str, kept: &[u8]) -> Result<String, Refusal> {
        self.settle();
        match self {
            Self::Core(engine) => engine.open_kept(url, kept),
            Self::Kept(device) => {
                let opened = device.started.engine.0.open_kept(url, kept);
                device.settled();
                opened
            }
        }
    }

    /// Take what the turns since the last call did, and post what they wrote to the store.
    pub(crate) fn settle(&mut self) {
        if let Self::Kept(device) = self {
            device.started.engine.0.settle(device.unsettled);
            device.settled();
        }
    }

    /// Take the store's answers. When this is true, the host drains the session.
    pub(crate) fn take_answers(&mut self) -> bool {
        self.settle();
        let Self::Kept(device) = self else {
            return false;
        };
        let answered = device.started.pump() > 0;
        device.settled();
        answered
    }

    pub(crate) fn awaiting_records(&self) -> bool {
        matches!(self, Self::Kept(device) if device.started.outstanding > 0)
    }
}

#[cfg(all(exact_native, any(exact_select_control, exact_android_toggles)))]
impl crate::Session {
    /// Each handler needs its own engine turn so the next one sees the write.
    pub(crate) fn collection_control(
        &mut self,
        target: exact_scene::Target,
        value: &str,
        now_ms: u64,
    ) -> bool {
        use exact_scene::NativeEvent::{ControlChange, ControlInput};
        let mut delivered = false;
        for kind in [ControlInput, ControlChange] {
            let event = Event::Native {
                target,
                kind,
                request: 0,
                value: value.into(),
            };
            delivered |= self.run_displayed(
                target.revision,
                target.generation,
                event.into(),
                now_ms,
                false,
            );
        }
        delivered
    }
}

impl Device {
    fn settled(&mut self) {
        self.unsettled = self.started.engine.0.next_turn_index();
        self.started.post_released();
    }
}

/// The next window can open the store once this one returns.
impl Drop for Device {
    fn drop(&mut self) {
        let ended = self.started.end(LIMIT);
        if ended.unsaved > 0 || ended.store_close.is_some() {
            eprintln!("The collection closed with changes not saved: {ended:?}");
        }
    }
}

pub(crate) struct Local(Collecting);

impl Collection for Local {
    type Capability = CollectionCapability;
    fn opening(&mut self) -> Option<CollectionWork<CollectionCapability>> {
        self.0.opening()
    }
    fn take_collection_work(&mut self) -> Vec<CollectionWork<CollectionCapability>> {
        self.0.take_collection_work()
    }
    fn deliver_collection(
        &mut self,
        capability: &CollectionCapability,
        reply: CollectionReply,
    ) -> Verdict {
        self.0.deliver_collection(capability, reply)
    }
    fn close_served(&mut self) {
        self.0.close_served()
    }
    fn unsaved(&self) -> usize {
        self.0.unsaved()
    }
    fn unconfirmed(&self) -> usize {
        self.0.unconfirmed()
    }
    fn rollbacks_owed(&self) -> usize {
        self.0.rollbacks_owed()
    }
    fn unstored_replies(&self) -> usize {
        self.0.unstored_replies()
    }
    fn unshown_refusals(&self) -> usize {
        self.0.unshown_refusals()
    }
}

/// Open the store, then the engine over it. This waits for the writer, so it runs on the owner
/// thread. The last window can still be closing the store.
pub(crate) fn start(
    app: &AndroidApp,
    kept: &Kept,
    session: u64,
    platform: Box<dyn StyledPlatform>,
    viewport: Viewport,
    wake: impl Fn() + Send + Sync + 'static,
    core: impl FnOnce(&AndroidApp, Box<dyn StyledPlatform>, exact_plan::Plan) -> Result<CoreEngine, String>
        + 'static,
) -> Result<ActiveEngine, String> {
    let app = app.clone();
    let make = move |plan| core(&app, platform, plan);
    let make = Rc::new(std::cell::Cell::new(Some(make)));
    let wake = Arc::new(wake);
    let until = Instant::now() + PATIENCE;
    loop {
        let make = Rc::clone(&make);
        let inner = move |plan| (make.take().expect("one engine for one start"))(plan);
        match attempt(kept, session, viewport, wake.clone(), inner) {
            Ok(mut started) => {
                // The start's receiver has closed. Rearm the writer so the first read
                // wakes the window even if the open and its wake arrived separately.
                started.pump();
                return Ok(ActiveEngine::Kept(Box::new(Device {
                    unsettled: started.engine.0.next_turn_index(),
                    started,
                })));
            }
            Err(why) if busy(&why) && Instant::now() < until => {
                std::thread::sleep(Duration::from_millis(20));
            }
            Err(why) => return Err(why.message()),
        }
    }
}

fn busy(refused: &StartRefused) -> bool {
    matches!(
        refused.why,
        Why::Store(Refused::Store(exact_store_api::Refusal::Busy))
    )
}

fn attempt(
    kept: &Kept,
    session: u64,
    viewport: Viewport,
    wake: Arc<impl Fn() + Send + Sync + 'static>,
    inner: impl FnOnce(exact_plan::Plan) -> Result<CoreEngine, String> + 'static,
) -> Result<Started<Local>, StartRefused> {
    let plan = CollectionPlan::decode(&kept.envelope, Admission::Open)
        .map_err(|e| StartRefused::envelope(&kept.path, e))?;
    let partition = collection_partition(&plan.plan().app_id, &plan.declaration().name);
    let collection = CollectionLinks::for_admitted_plan(&plan);
    let writer = match collection.has_projected_order() {
        true => ProjectedOrigin::LINKS,
        false => None,
    };
    let (answered, answers) = mpsc::channel();
    let mut starting = exact_origin_start::start_admitted(
        plan,
        ProductLinks { collection, writer },
        kept.path.clone(),
        move || NativeDirectory::new(partition, Default::default()),
        exact_engine_origin::descriptor,
        LIMIT,
        move || {
            if answered.send(()).is_err() {
                wake();
            }
        },
        move |launch, selection| {
            let origin = Origin {
                app_id: launch.app_id,
                epoch: launch.epoch,
                draws: Draws::Live(Box::new(|| {
                    let mut key = [0; 16];
                    getrandom::fill(&mut key).expect("system randomness for a record's key");
                    key
                })),
            };
            Collecting::opened_selected(selection, session, viewport, origin, |plan, _| inner(plan))
                .map(Local)
        },
    )?
    .joining();
    loop {
        starting = match starting.pump() {
            Progress::Waiting(next) => next,
            Progress::Ready(started) => return Ok(started),
            Progress::Refused(why) => return Err(why),
        };
        let left = starting
            .deadline()
            .saturating_duration_since(Instant::now());
        let _ = answers.recv_timeout(left);
    }
}
