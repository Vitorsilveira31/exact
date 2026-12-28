//! Two windows of one app over a device's login and its account's partition. Each scenario
//! passes, and fails under each fault seeded for it.
#[path = "../../tests/support/mod.rs"]
mod support;

use super::*;
use crate::{AccountDoor, DoorWork, Phase, SignInStep, SignInWork};
use exact_engine_api::{Reply, Verdict};
use exact_plan::collection::{Admission, CollectionPlan};
use exact_plan::Value;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::time::{Duration, Instant};
use support::*;

/// A fault in the door, for a scenario that must notice it.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub(crate) enum Seed {
    #[default]
    None,
    /// The call that changed the login is answered while the windows still show the old one.
    AnswersFirst,
    /// A sign-out that failed leaves the windows where they are, whatever the record says.
    ByOutcome,
    /// The requests and the sign-in of a window outlive it.
    KeepsWork,
    /// The engines of a login that ended are still asked for their work.
    AsksOn,
    /// The last window that closes takes its waiting edits with it.
    FencesLast,
    /// No window takes what another one saved of the persisted state.
    SharesNothing,
    /// The persisted state of one login is there for the next.
    KeepsSettings,
    /// The windows of a locked app have the persisted state of its login.
    OneStore,
}

const A: u64 = 3;
const B: u64 = 4;
const BOUND: Duration = Duration::from_secs(60);

type Windowed<'a> = AccountDoor<'a, Hooked, Gated, Many>;

/// The app: its windows' views, a person who signs in, and a carrier.
struct App<'a> {
    door: Windowed<'a>,
    app: Arc<ExactApp>,
    signal: Arc<Signal>,
    /// The fixture account the person picks in the sign-in sheet.
    pick: &'static str,
    /// The notes that each open window's view shows, sorted.
    views: BTreeMap<u64, Vec<String>>,
    windows: Vec<u64>,
    /// How often the login changed and every view was taken out.
    left: usize,
    /// Requests are kept in `held`, unsent, while this is set.
    holds: bool,
    held: Vec<DoorWork>,
    sent: Vec<Sent>,
    results: Vec<Result<Verdict, Verdict>>,
}

impl<'a> App<'a> {
    fn launch(world: &'a World, seed: Seed) -> Self {
        let read = CollectionPlan::decode_extended;
        let plan = CollectionPlan::decode_with_account(&world.envelope, Admission::Open, read);
        let app = ExactApp::new(plan.unwrap().plan().clone());
        let signal = Arc::new(Signal::default());
        let wake = signal.clone();
        let mut door = AccountDoor::open_windows(
            world.config(vec![SECRET.into()], BOUND, None),
            &world.store,
            world.directories(),
            Many::new(app.clone(), product(world.draws.clone()).window_opener()),
            Arc::new(move || wake.ring()),
        )
        .unwrap();
        door.seed = seed;
        Self {
            door,
            app,
            signal,
            pick: "alice",
            views: BTreeMap::new(),
            windows: Vec::new(),
            left: 0,
            holds: false,
            held: Vec::new(),
            sent: Vec::new(),
            results: Vec::new(),
        }
    }

    /// Two windows, signed in as alice, each with a note of its own.
    fn signed_in(world: &'a World, seed: Seed) -> Self {
        let mut app = Self::launch(world, Seed::None);
        app.open(A);
        app.open(B);
        app.settle();
        app.press(A, "sign-in");
        app.add(A, "a1");
        app.add(B, "b1");
        assert_eq!(app.states(), ["signed-in"; 2]);
        app.door.seed = seed;
        app
    }

    fn open(&mut self, id: u64) {
        self.door.open_window(id, "/");
        self.windows.push(id);
    }

    fn close(&mut self, id: u64) {
        self.door.close_window(id);
        self.windows.retain(|window| *window != id);
        self.views.remove(&id);
    }

    /// One turn of the host: pump, take the views out when the login changed, and present.
    fn turn(&mut self) {
        assert_eq!(self.app.window_count(), self.windows.len());
        self.door.pump();
        if self.door.leaving() {
            for id in &self.windows {
                let answered = [("signInAttempt"), ("signOutAttempt")]
                    .map(|call| self.outcome(*id, call))
                    .concat();
                assert_eq!(answered, "", "window {id} still shows {:?}", self.views);
            }
            self.views.clear();
            self.left += 1;
            self.door.views_gone();
        }
        self.present();
    }

    fn present(&mut self) {
        for id in self.windows.clone() {
            self.door.window_mut(id).map(acknowledge);
            let shown = self.notes(id);
            self.views.insert(id, shown);
        }
    }

    fn settle(&mut self) {
        let deadline = Instant::now() + BOUND;
        loop {
            let seen = self.signal.count();
            self.turn();
            let steps = self.door.take_sign_in();
            let refresh = self.door.take_refresh();
            assert!(refresh.is_empty(), "no token expires here");
            let work = self.door.take_work();
            assert!(self.door.take_calls().is_empty());
            let idle = steps.is_empty() && work.is_empty();
            for step in steps {
                self.step(step);
            }
            match self.holds {
                true => self.held.extend(work),
                false => work.iter().for_each(|work| self.send(work)),
            }
            if idle && self.door.settled() {
                return self.present();
            }
            if !self.door.settled() && !self.door.leaving() {
                let until = self.door.deadline().map_or(deadline, |at| at.min(deadline));
                self.signal.after(seen, until, deadline);
            }
        }
    }

    fn step(&mut self, work: SignInWork) {
        match work.step() {
            SignInStep::Authorize { url } => {
                let callback = authorize(url, self.pick);
                self.door.authorized(work.ticket(), callback);
            }
            SignInStep::Password => unreachable!("these worlds sign in through a browser"),
            SignInStep::Exchange { .. } => {
                let reply = work.exchange_with(&Counted::new()).unwrap();
                self.door.exchanged(work.ticket(), reply);
            }
        }
    }

    fn send(&mut self, work: &DoorWork) {
        let sent = &mut self.sent;
        let pending = self.door.dispatch(work, |out| send(sent, out));
        let result = pending.map(|out| self.door.deliver(work.capability(), out.reply()));
        self.results.push(result);
    }

    fn post(&mut self, id: u64, control: &str, text: Option<&str>) {
        let engine = self.door.window_mut(id).expect("the window has an engine");
        post(engine, control, text);
    }

    fn press(&mut self, id: u64, control: &str) {
        self.post(id, control, None);
        self.settle();
    }

    /// Add a note without a turn of the host: the edit is admitted, not posted.
    fn admit(&mut self, id: u64, title: &str) {
        self.post(id, "draft", Some(title));
        self.post(id, "add", None);
    }

    fn add(&mut self, id: u64, title: &str) {
        self.admit(id, title);
        self.settle();
    }

    fn engine(&self, id: u64) -> &AccountEngine {
        self.door.window(id).expect("the window has an engine")
    }

    fn state(&self, id: u64) -> String {
        match self.engine(id).resource("account") {
            Some(Value::Record(fields)) => fields[0].as_str().unwrap().into(),
            other => panic!("the account is answered: {other:?}"),
        }
    }

    fn states(&self) -> Vec<String> {
        self.windows.iter().map(|id| self.state(*id)).collect()
    }

    fn notes(&self, id: u64) -> Vec<String> {
        let Some(Value::List(rows)) = self.door.window(id).and_then(|e| e.slot("notes")) else {
            return Vec::new();
        };
        let title = |row: &Value| match row {
            Value::Record(fields) => fields[1].as_str().unwrap().to_owned(),
            _ => panic!("a note is a record"),
        };
        let mut titles: Vec<_> = rows.iter().map(title).collect();
        titles.sort();
        titles
    }

    /// The code of the last answer to the window's `call`, empty before it has one.
    fn outcome(&self, id: u64, call: &str) -> String {
        let text = format!("{:?}", self.door.window(id).and_then(|e| e.slot(call)));
        let codes = [
            "signed_in",
            "signed_out",
            "sign_in_in_progress",
            "storage",
            "credential",
        ];
        let code = codes.into_iter().find(|code| text.contains(code));
        code.unwrap_or_default().into()
    }
}

/// `scenario` passes as built, and fails under each of `seeds` for the reason beside it.
fn seeded(scenario: impl Fn(Seed), seeds: &[(Seed, &str)]) {
    scenario(Seed::None);
    for (seed, reason) in seeds {
        let failed = catch_unwind(AssertUnwindSafe(|| scenario(*seed)));
        let why = failed.expect_err("a fault is noticed");
        let why = why.downcast::<String>().expect("a formatted reason");
        assert!(
            why.contains(reason),
            "{seed:?} is noticed for {reason:?}: {why}"
        );
    }
}

#[test]
fn a_sign_out_is_answered_when_no_window_shows_the_account() {
    seeded(
        |seed| {
            let world = World::new();
            let mut app = App::signed_in(&world, seed);
            assert_eq!(
                app.views,
                BTreeMap::from([A, B].map(|id| (id, app.notes(id))))
            );
            assert_eq!(app.notes(A), ["a1", "b1"]);
            let (left, generation) = (app.left, app.door.generation());
            // An edit that waits when the login ends is lost.
            app.admit(B, "waiting");

            app.press(A, "sign-out");
            assert_eq!(app.left, left + 1);
            assert!(app.door.generation() > generation);
            assert_eq!(app.states(), ["signed-out"; 2]);
            assert_eq!(app.views, BTreeMap::from([A, B].map(|id| (id, vec![]))));
            assert_eq!(app.engine(B).slot("draft"), Some(&Value::str("")));

            // Another account's sign-in, from the other window, takes both along.
            app.pick = "bob";
            app.press(B, "sign-in");
            assert_eq!(app.states(), ["signed-in"; 2]);
            assert_eq!(app.notes(A), [""; 0]);
            app.add(A, "bob's");
            assert_eq!(app.notes(B), ["bob's"]);

            // The first account's notes are where they were.
            app.press(B, "sign-out");
            app.pick = "alice";
            app.press(A, "sign-in");
            assert_eq!([A, B].map(|id| app.notes(id)), [["a1", "b1"]; 2]);
        },
        &[(Seed::AnswersFirst, "still shows")],
    );
}

#[test]
fn a_login_that_ended_elsewhere_takes_every_window_along() {
    let world = World::new();
    let mut app = App::signed_in(&world, Seed::None);
    other(&world).sign_out().unwrap();
    app.door.pump();
    assert!(app.door.leaving());
    // A window that opens before the views are gone waits for the login that follows.
    app.open(5);
    assert!(app.door.window(5).is_none());
    app.settle();
    assert_eq!(app.states(), ["signed-out"; 3]);
    assert!(app.views.values().all(Vec::is_empty));
}

#[test]
fn a_late_answer_changes_nothing_of_the_next_login() {
    let world = World::new();
    let mut app = App::launch(&world, Seed::None);
    app.open(A);
    app.open(B);
    app.holds = true;
    app.press(A, "sign-in");
    let late = app.held.iter().find(|work| work.capability().window() == A);
    let late = late
        .expect("a signed-in window asks for the profile")
        .clone();

    app.press(B, "sign-out");
    app.pick = "bob";
    app.holds = false;
    app.press(B, "sign-in");
    let before = format!("{:?}", app.engine(A).resource("profile"));
    let body = br#"{"subject":"alice"}"#.to_vec();
    let reply = Reply::Response {
        status: 200,
        headers: vec![],
        body,
    };
    let verdict = app.door.deliver(late.capability(), reply);
    assert_eq!(verdict, Verdict::StaleGeneration);
    app.settle();
    assert_eq!(format!("{:?}", app.engine(A).resource("profile")), before);
    let unsent = app.door.dispatch(&late, |_| ());
    assert_eq!(unsent, Err(Verdict::StaleGeneration));
}

#[test]
fn a_failed_sign_out_is_judged_by_the_login_record() {
    // Refused before the record is written: the windows stay, and the caller hears why.
    let world = World::new();
    let mut app = App::signed_in(&world, Seed::None);
    let left = app.left;
    world
        .store
        .backend()
        .fail_write("auth.session", Fail::Refused);
    app.press(A, "sign-out");
    assert_eq!(
        (app.left, app.outcome(A, "signOutAttempt").as_str()),
        (left, "storage")
    );
    assert_eq!(app.notes(B), ["a1", "b1"]);

    // The record says signed out: no window shows a note when the caller is answered.
    seeded(
        |seed| {
            let world = World::new();
            let mut app = App::signed_in(&world, seed);
            let left = app.left;
            world
                .store
                .backend()
                .fail_write("auth.session", Fail::Unconfirmed);
            app.press(A, "sign-out");
            assert_eq!(app.left, left + 1);
            assert_eq!(app.states(), ["signed-out"; 2]);
        },
        &[(Seed::ByOutcome, "still shows")],
    );
    let world = World::new();
    let mut app = App::signed_in(&world, Seed::None);
    let left = app.left;
    let store = world.store.backend();
    store.fail_write("auth.slot.", Fail::Refused);
    app.press(A, "sign-out");
    assert!(!store.fails(), "a sign-out deletes the login's token");
    assert_eq!(app.left, left + 1);
    assert_eq!([A, B].map(|id| app.notes(id)), [[""; 0]; 2]);
}

#[test]
fn no_window_shows_a_note_while_the_record_cannot_be_read() {
    seeded(
        |seed| {
            let world = World::new();
            let mut app = App::signed_in(&world, seed);
            let store = world.store.backend();
            store.fail_write("auth.session", Fail::Unconfirmed);
            // Another process takes the lease between the failed write and the read after it.
            let (hold, held) = std::sync::mpsc::channel();
            let beside = FileStore::open(world.credentials.path());
            app.post(A, "sign-out", None);
            store.before_lease(2, move || hold.send(beside.hold()).unwrap());
            for _ in 0..20 {
                app.turn();
                std::thread::sleep(Duration::from_millis(10));
            }
            let views = &app.views;
            assert!(views.values().all(Vec::is_empty), "shows a note: {views:?}");
            let lease = held.try_recv().expect("the record was read again");
            assert!(app.door.deadline().is_some());
            assert_ne!(app.door.phase(), Phase::Inside);
            drop(lease);
            app.settle();
            assert_eq!(app.states(), ["signed-out"; 2]);
        },
        &[(Seed::ByOutcome, "shows a note")],
    );
}

#[test]
fn a_window_that_closes_ends_its_own_requests_only() {
    seeded(
        |seed| {
            let world = World::new();
            let mut app = App::launch(&world, seed);
            app.open(A);
            app.open(B);
            app.settle();
            // Window A's sheet is open when A closes: B can sign in.
            app.post(A, "sign-in", None);
            app.door.pump();
            app.close(A);
            app.holds = true;
            app.press(B, "sign-in");
            assert_eq!(app.states(), ["signed-in"]);

            // Each window asks for the profile, under the same number.
            app.open(3 + B);
            app.settle();
            let numbers: Vec<_> = (app.held.iter())
                .map(|work| AccountEngine::info(work.capability().engine()).ticket)
                .collect();
            assert_eq!(numbers.len(), 2);
            assert_eq!(numbers[0], numbers[1]);
            app.close(B);
            app.holds = false;
            for work in std::mem::take(&mut app.held) {
                app.send(&work);
            }
            assert_eq!(app.sent.len(), 1, "the closed window's request left");
            let refused = Err(Verdict::StaleGeneration);
            assert_eq!(app.results, [refused, Ok(Verdict::Accepted)]);
        },
        &[(Seed::KeepsWork, "sign_in_in_progress")],
    );
}

#[test]
fn a_closed_windows_work_is_not_handed_out() {
    seeded(
        |seed| {
            let world = World::new();
            let mut app = App::launch(&world, seed);
            app.open(A);
            app.open(B);
            app.press(A, "sign-in");
            app.open(3 + B);
            app.door.pump();
            app.close(3 + B);
            let work = app.door.take_work();
            assert!(work.is_empty(), "a closed window asks: {work:?}");
        },
        &[(Seed::KeepsWork, "a closed window asks")],
    );
}

/// A window that asks for its profile, answered that the token expired: a refresh step waits.
fn expire(app: &mut App<'_>, id: u64) {
    app.holds = true;
    app.open(id);
    app.settle();
    let work = app.held.pop().expect("the window asks for its profile");
    let expired = Reply::Response {
        status: 401,
        headers: vec![],
        body: vec![],
    };
    assert_eq!(
        app.door.deliver(work.capability(), expired),
        Verdict::Queued
    );
}

#[test]
fn nothing_more_is_asked_for_a_login_that_ended() {
    seeded(
        |seed| {
            let world = World::new();
            let mut app = App::signed_in(&world, seed);
            expire(&mut app, 5);
            // The new window hears its account, and the first signs out, in one pump.
            app.open(1);
            app.post(A, "sign-out", None);
            app.door.pump();
            assert!(app.door.leaving());
            let work = app.door.take_work();
            assert!(work.is_empty(), "an ended login asks: {work:?}");
            let steps = app.door.take_refresh();
            assert!(steps.is_empty(), "an ended login refreshes: {steps:?}");
            app.settle();
            assert_eq!(app.states(), ["signed-out"; 4]);
        },
        &[(Seed::AsksOn, "an ended login asks")],
    );
}

#[test]
fn a_closed_window_waits_for_no_refresh() {
    seeded(
        |seed| {
            let world = World::new();
            let mut app = App::signed_in(&world, seed);
            expire(&mut app, 5);
            app.close(5);
            let steps = app.door.take_refresh();
            assert!(steps.is_empty(), "a closed window refreshes: {steps:?}");
            app.settle();
        },
        &[(Seed::KeepsWork, "a closed window refreshes")],
    );
}

#[test]
fn a_window_that_closes_while_the_account_opens_stays_closed() {
    let world = World::new();
    let mut app = App::signed_in(&world, Seed::None);
    app.close(A);
    app.close(B);
    app.settle();
    app.open(A);
    app.open(B);
    assert_eq!(app.door.phase(), Phase::Starting);
    app.close(A);
    app.settle();
    assert!(app.door.window(A).is_none());
    app.add(B, "b2");
    assert_eq!(app.notes(B), ["a1", "b1", "b2"]);
}

/// A sign-out needs the lease, so none comes between an answer and the file that keeps it.
#[test]
fn an_answer_is_kept_before_the_lease_is_let_go() {
    let profile = "else empty(subject=\"\")";
    let world = World::with(|source| source.replace(profile, &format!("{profile} keep")));
    let mut app = App::launch(&world, Seed::None);
    app.open(A);
    app.holds = true;
    app.press(A, "sign-in");
    let work = app.held.pop().expect("the window asks for its profile");
    let accounts = world.base().join("Accounts");
    let kept = move || {
        let mut accounts = std::fs::read_dir(&accounts).unwrap();
        accounts.any(|account| account.unwrap().path().join("kept.exkp").exists())
    };
    assert!(!kept());
    let released = Arc::new(std::sync::Mutex::new(Vec::new()));
    let seen = released.clone();
    let store = world.store.backend();
    store.at_release(move || seen.lock().unwrap().push(kept()));
    let body = br#"{"subject":"alice"}"#.to_vec();
    let reply = Reply::Response {
        status: 200,
        headers: vec![],
        body,
    };
    let verdict = app.door.hand_reply(work.capability(), reply);
    assert_eq!(verdict, Verdict::Accepted);
    assert_eq!(*released.lock().unwrap(), [true]);
}

#[test]
fn the_last_window_saves_its_edits_and_the_login_stays() {
    seeded(
        |seed| {
            let world = World::new();
            let mut app = App::signed_in(&world, seed);
            let generation = app.door.generation();
            app.close(B);
            app.admit(A, "a2");
            app.admit(A, "a3");
            app.close(A);
            assert_eq!(app.door.phase(), Phase::Closing);
            // It waits for the close, and needs no sign-in.
            app.open(B);
            app.settle();
            assert_eq!(app.states(), ["signed-in"]);
            let saved = ["a1", "a2", "a3", "b1"];
            assert_eq!(app.notes(B), saved, "a closed window's edits are saved");
            assert_eq!((app.door.generation(), app.left), (generation, 1));

            app.close(B);
            app.settle();
            assert_eq!(app.door.phase(), Phase::Outside);
            assert!(app.door.window(B).is_none());
        },
        &[(Seed::FencesLast, "a closed window's edits")],
    );
}

/// The app remembers whether a card shows its readings, and `look` acts on that.
fn readings(source: String) -> String {
    let edits = [
        (
            "component Notebook:\n",
            "component Notebook:\n  state readings = true persist\n  state seen = \"\"\n",
        ),
        (
            "  action typeTitle",
            "  action hide\n    readings = false\n  action look\n    seen = readings ? \"shown\" : \"hidden\"\n  action typeTitle",
        ),
        (
            "      button \"Add\"",
            "      button \"Hide\" press=hide testId=\"hide\"\n      button \"Look\" press=look testId=\"look\"\n      button \"Add\"",
        ),
    ];
    edits.iter().fold(source, |source, (from, to)| {
        assert_eq!(source.matches(from).count(), 1, "{from}");
        source.replacen(from, to, 1)
    })
}

#[test]
fn a_persisted_state_reaches_every_window_of_the_login() {
    seeded(
        |seed| {
            let world = World::with(readings);
            let mut app = App::signed_in(&world, seed);
            app.post(A, "draft", Some("half an answer"));
            let place = app.engine(A).url();
            app.press(B, "hide");
            for id in [A, B] {
                let shown = app.engine(id).slot("readings");
                assert_eq!(
                    shown,
                    Some(&Value::Bool(false)),
                    "window {id} shows readings"
                );
            }
            let draft = app.engine(A).slot("draft");
            assert_eq!(draft, Some(&Value::str("half an answer")));
            assert_eq!((app.engine(A).url(), app.notes(A)), (place, app.notes(B)));

            // A window that opens later starts with it.
            app.open(5);
            app.settle();
            assert_eq!(app.engine(5).slot("readings"), Some(&Value::Bool(false)));

            // It belongs to the login: the next one starts from the declared value.
            app.press(B, "sign-out");
            app.pick = "bob";
            app.press(B, "sign-in");
            assert_eq!(app.states(), ["signed-in"; 3]);
            for id in [A, B, 5] {
                let shown = app.engine(id).slot("readings");
                let kept = "the next login finds it hidden";
                assert_eq!(shown, Some(&Value::Bool(true)), "{kept}");
            }
        },
        &[
            (Seed::SharesNothing, "window 3 shows readings"),
            (Seed::KeepsSettings, "the next login finds it hidden"),
        ],
    );
}

#[test]
fn a_locked_app_shows_no_persisted_state_of_its_login() {
    seeded(
        |seed| {
            let world = World::with(readings);
            let mut app = App::signed_in(&world, seed);
            let shared = &mut app.door.windows.shared;
            if seed == Seed::OneStore {
                shared.outside = shared.inside.clone();
            }
            app.press(B, "hide");
            for (locked, state, readings) in [(true, "locked", true), (false, "signed-in", false)] {
                world.lock(locked);
                app.door.retry_unlock();
                app.settle();
                assert_eq!(app.states(), [state; 2]);
                for id in [A, B] {
                    let shown = app.engine(id).slot("readings");
                    assert_eq!(
                        shown,
                        Some(&Value::Bool(readings)),
                        "readings while {state}"
                    );
                }
            }
        },
        &[(Seed::OneStore, "readings while locked")],
    );
}

#[test]
fn an_input_acts_on_a_persisted_state_before_the_wake() {
    let world = World::with(readings);
    let mut app = App::signed_in(&world, Seed::None);
    // No turn of the host in between.
    app.post(B, "hide", None);
    app.post(A, "look", None);
    assert_eq!(app.engine(A).slot("seen"), Some(&Value::str("hidden")));
}
