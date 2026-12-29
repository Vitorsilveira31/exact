use super::*;
use exact_engine_carrier::Need;
use std::{cell::Cell, sync::mpsc};

fn call(ticket: Ticket) -> Call<CapabilityInfo> {
    let capability = serde_json::from_value(serde_json::json!({
        "session": 1, "generation": 1, "owner": 0, "ticket": ticket, "kind": "OneShot"
    }))
    .unwrap();
    Call {
        capability,
        target: "message".into(),
        source: format!("source{ticket}"),
        args: vec![],
    }
}

fn shell(script: &str) -> Command {
    let mut command = Command::new("/bin/sh");
    command.args(["-c", script]);
    command
}

#[test]
fn a_cancelled_answer_is_discarded_on_the_live_pipe() {
    let mut channel = CarrierChannel::new(Box::new(|| {
        shell(
            r#"read -r a; read -r b
printf '%s\n' 'exact-carrier {"key":1,"reply":{"Called":{"Ok":[1]}}}' \
              'exact-carrier {"key":2,"reply":{"Called":{"Ok":[2]}}}'"#,
        )
    }));
    assert!(channel.ask(call(1)).is_empty());
    channel.cancel(1);
    let next = call(2);
    let capability = next.capability.clone();
    assert!(channel.ask(next).is_empty());
    assert_eq!(
        channel.receive(Duration::from_secs(5)),
        [(capability, Reply::Called(Ok(vec![2])))]
    );
    assert!(!channel.is_pending());
}

#[test]
fn cancelling_queued_replies_preserves_order_and_releases_burst_capacity() {
    let inbox = Inbox::default();
    for key in 0..512 {
        inbox.lock().slots.insert(key, None);
        inbox.put(
            0,
            Heard::Answered(Answered {
                key,
                reply: Reply::Called(Ok(vec![])),
            }),
        );
    }
    for key in 128..384 {
        inbox.cancel(key);
    }
    for expected in (0..128).chain(384..512) {
        let Some(Heard::Answered(reply)) = inbox.next(Duration::ZERO) else {
            panic!("missing answer {expected}")
        };
        assert_eq!(reply.key, expected);
    }
    assert!(inbox.next(Duration::ZERO).is_none());
    assert!(inbox.lock().slots.capacity() <= 256);
}

#[test]
fn process_loss_fails_only_pending_calls_and_the_next_ask_restarts() {
    let started = Cell::new(false);
    let mut channel = CarrierChannel::new(Box::new(move || {
        if started.replace(true) {
            shell(
                r#"read -r a; printf '%s\n' 'exact-carrier {"key":2,"reply":{"Called":{"Ok":[2]}}}'"#,
            )
        } else {
            shell("read -r a; exit 17")
        }
    }));
    let first = call(1);
    let capability = first.capability.clone();
    assert!(channel.ask(first).is_empty());
    let replies = channel.receive(Duration::from_secs(5));
    assert!(
        matches!(replies.as_slice(), [(info, Reply::Called(Err(why)))]
        if info == &capability && why.message.starts_with("source1: the carrier ended")
        && why.kind == CallFailureKind::Unavailable)
    );
    assert!(!channel.is_pending());
    let second = call(2);
    let capability = second.capability.clone();
    assert!(channel.ask(second).is_empty());
    assert_eq!(
        channel.receive(Duration::from_secs(5)),
        [(capability, Reply::Called(Ok(vec![2])))]
    );
}

#[derive(Default, Debug)]
pub(super) struct Work {
    seed_scan: bool,
    keys: usize,
    visits: usize,
    writes: usize,
    starts: usize,
}

impl Work {
    pub fn lookup<C>(&mut self, sent: &BTreeMap<Ticket, C>) {
        self.keys += 1;
        if self.seed_scan {
            for entry in sent.values() {
                std::hint::black_box(entry);
                self.visits += 1;
            }
        }
    }
    pub fn change_and_send(&mut self) {
        self.keys += 1;
        self.writes += 1;
    }
    pub fn remove(&mut self) {
        self.keys += 1;
    }
    pub fn start(&mut self) {
        self.starts += 1;
    }
    pub fn visit(&mut self, entries: usize) {
        self.visits += entries;
    }
}

fn cost(pending: usize, seed_scan: bool) -> Result<(), String> {
    let script = format!(
        "left={}; until [ \"$left\" -eq 0 ]; do read -r line || exit 1; left=$((left-1)); done; exit 17",
        pending + 1
    );
    #[cfg(debug_assertions)]
    let started = CarrierStarts::counting();
    #[cfg(not(debug_assertions))]
    let started = CarrierStarts::default();
    let mut channel =
        CarrierChannel::with_starts(Box::new(move || shell(&script)), started.clone());
    channel.carried.work.seed_scan = seed_scan;
    let start = Instant::now();
    for ticket in 1..=pending as u64 {
        assert!(channel.ask(call(ticket)).is_empty());
    }
    let work = &mut channel.carried.work;
    let first_starts = work.starts;
    #[cfg(debug_assertions)]
    assert_eq!(started.count(), 1);
    *work = Work {
        seed_scan,
        ..Work::default()
    };
    channel.cancel(1);
    let ask = pending as u64 + 1;
    assert!(channel.ask(call(ask)).is_empty());
    let settled = channel.receive(Duration::from_secs(5));
    assert_eq!(settled.len(), pending);
    assert!(settled
        .iter()
        .enumerate()
        .all(|(i, (info, reply))| info.ticket == (i + 2) as u64
            && matches!(reply, Reply::Called(Err(_)))));
    let work = &channel.carried.work;
    eprintln!(
        "{pending} retained calls: {work:?}, elapsed {:?}",
        start.elapsed()
    );
    #[cfg(debug_assertions)]
    assert_eq!(started.count(), 1);
    if (
        first_starts,
        work.starts,
        work.keys,
        work.writes,
        work.visits,
    ) != (1, 0, 3, 1, pending)
    {
        return Err(format!(
            "one cancellation, one ask and one loss at {pending}: {work:?}"
        ));
    }
    Ok(())
}

#[test]
fn carried_work_visits_only_the_touched_keys_and_fails_each_pending_call_once() {
    for pending in [2, 16, 128] {
        cost(pending, false).unwrap();
        assert!(cost(pending, true)
            .unwrap_err()
            .contains("one cancellation, one ask and one loss"));
    }
}

#[test]
fn a_broken_input_keeps_the_answer_already_written() {
    let mut channel = CarrierChannel::new(Box::new(|| {
        shell(
            r#"read -r a
printf '%s\n' 'exact-carrier {"key":1,"reply":{"Called":{"Ok":[1]}}}'
exit 17"#,
        )
    }));
    let first = call(1);
    let first_info = first.capability.clone();
    assert!(channel.ask(first).is_empty());
    // Let the reader observe the exit before the actor applies either notice.
    let answer = channel.carried.inbox.next(Duration::from_secs(2)).unwrap();
    let end = channel.carried.inbox.next(Duration::from_secs(2)).unwrap();
    assert!(matches!(end, Heard::Ended(_)));

    let second = call(2);
    let second_info = second.capability.clone();
    assert!(
        channel.ask(second).is_empty(),
        "the write discarded a queued answer"
    );
    assert_eq!(
        channel.carried.heard(answer, |_| true),
        [(first_info, Reply::Called(Ok(vec![1])))]
    );
    let failed = channel.carried.heard(end, |_| true);
    assert!(matches!(
        failed.as_slice(), [(info, Reply::Called(Err(failure)))]
        if info == &second_info && failure.message.starts_with("source2: the carrier ended")
    ));
    assert!(!channel.is_pending());
}

#[test]
fn retired_notices_cannot_answer_a_ticket_reused_by_the_next_process() {
    let starts = Cell::new(0);
    let mut channel = CarrierChannel::waking(
        Box::new(move || {
            let run = starts.get() + 1;
            starts.set(run);
            shell(&format!(
                r#"read -r line; printf '%s\n' 'exact-carrier {{"key":1,"reply":{{"Called":{{"Ok":[{run}]}}}}}}'; read -r line"#
            ))
        }),
        CarrierStarts::default(),
    );
    let (wake, woke) = mpsc::channel();
    channel.set_wake(Some(Arc::new(move || {
        let _ = wake.send(());
    })));
    channel.ask(call(1));
    channel.arm(false);
    woke.recv_timeout(Duration::from_secs(2)).unwrap();
    channel.begin_pump(true);
    channel.retire();
    assert!(channel.receive(Duration::ZERO).is_empty());
    assert!(woke.try_recv().is_err());

    let fresh = call(1);
    channel.ask(fresh.clone());
    channel.arm(false);
    woke.recv_timeout(Duration::from_secs(2)).unwrap();
    channel.begin_pump(true);
    assert_eq!(
        channel.receive(Duration::ZERO),
        [(fresh.capability, Reply::Called(Ok(vec![2])))]
    );
    channel.arm(false);
    assert!(woke.try_recv().is_err());
}

#[test]
fn a_released_call_wakes_the_owner_once_no_pump_runs() {
    let mut channel = CarrierChannel::waking(Box::new(|| shell("")), CarrierStarts::default());
    let release = channel.release_notice();
    let (wake, woke) = mpsc::channel();
    let woken = || woke.try_iter().count();
    // The app can release a call while the open handle still holds the host.
    release();
    channel.set_wake(Some(Arc::new(move || wake.send(()).unwrap())));
    assert_eq!(woken(), 0);
    channel.arm(false);
    release();
    assert_eq!(woken(), 1, "two releases need one turn");

    assert!(channel.begin_pump(true));
    release();
    assert_eq!(woken(), 0, "the owner is still in its turn");
    channel.arm(false);
    assert_eq!(woken(), 1);
    assert!(channel.begin_pump(true));
    channel.arm(false);
    assert_eq!(woken(), 0, "a taken release needs no more turns");
    assert!(!channel.begin_pump(true));
}

#[test]
fn a_wake_of_the_source_waits_for_the_answers_that_are_out() {
    let mut channel = CarrierChannel::waking(
        Box::new(|| shell("read a; read b")),
        CarrierStarts::default(),
    );
    let (tell, told) = mpsc::channel();
    channel.set_wake(Some(Arc::new(move || tell.send(()).unwrap())));
    channel.arm(false);
    let told = || told.try_iter().count();
    assert!(channel.ask(call(1)).is_empty());
    let (inbox, running) = (channel.carried.inbox.clone(), channel.carried.generation);
    inbox.put(running, Heard::Woke);
    assert_eq!((told(), channel.take_woken()), (0, false));
    channel.cancel(1);
    channel.arm(false);
    assert_eq!((told(), channel.take_woken()), (1, true));
    channel.begin_pump(true);
    channel.arm(false);
    assert_eq!((told(), channel.take_woken()), (0, false));
    // The carrier that woke has gone, so there is no source to read.
    channel.retire();
    inbox.put(running, Heard::Woke);
    assert_eq!((told(), channel.take_woken()), (0, false));
}

fn repeated_answers(pending: u64, seed: bool) -> Result<(), String> {
    let mut channel = CarrierChannel::waking(
        Box::new(move || {
            shell(&format!(
                r#"left={pending}
while [ "$left" -gt 0 ]; do read -r line || exit 1; left=$((left-1)); done
i=0
while [ "$i" -lt 10000 ]; do
  printf '%s\n' 'exact-carrier {{"key":1,"reply":{{"Called":{{"Ok":[1]}}}}}}' \
                 'exact-carrier {{"key":999,"reply":{{"Called":{{"Ok":[9]}}}}}}'
  i=$((i+1))
done
exit 17"#
            ))
        }),
        CarrierStarts::default(),
    );
    let (post, posted) = mpsc::channel();
    channel.set_wake(Some(Arc::new(move || {
        let _ = post.send(());
    })));
    channel.arm(false);
    channel.carried.inbox.lock().admit_unmatched = seed;
    let start = Instant::now();
    for ticket in 1..=pending {
        assert!(channel.ask(call(ticket)).is_empty());
    }
    let inbox = &channel.carried.inbox;
    let (wake, _) = inbox
        .available
        .wait_timeout_while(inbox.lock(), Duration::from_secs(5), |wake| !wake.ended)
        .unwrap();
    assert!(wake.ended, "the real carrier finished writing");
    let queued = wake.notices.len() - 1;
    drop(wake);

    let mut turns = 0;
    let mut delivered = Vec::new();
    while posted.try_recv().is_ok() {
        turns += 1;
        channel.begin_pump(true);
        delivered.push(channel.receive(Duration::ZERO));
        channel.arm(false);
    }
    eprintln!(
        "{pending} outstanding: {queued} queued answers, {turns} turns, {:?}",
        start.elapsed()
    );
    if queued != 1 || turns != 2 {
        return Err(format!(
            "one answer and one end need two turns, got {queued} answers in {turns} turns"
        ));
    }
    let [answer, failed] = delivered.as_slice() else {
        unreachable!("two owner turns")
    };
    assert_eq!(answer, &[(call(1).capability, Reply::Called(Ok(vec![1])))]);
    assert_eq!(
        failed.len() as u64,
        pending - 1,
        "one end fails every remaining call"
    );
    assert!(failed
        .iter()
        .all(|(_, reply)| matches!(reply, Reply::Called(Err(_)))));
    assert!(!channel.is_pending());
    Ok(())
}

#[test]
fn repeated_and_unsolicited_carrier_answers_take_no_queue_space_or_turns() {
    for pending in [2, 16] {
        repeated_answers(pending, false).unwrap();
        assert!(repeated_answers(pending, true)
            .unwrap_err()
            .contains("got 20000 answers in 20001 turns"));
    }
}

#[test]
fn the_wake_callback_can_lock_the_mailbox() {
    let mut channel = CarrierChannel::new(Box::new(|| {
        shell(
            r#"read -r a
printf '%s\n' 'exact-carrier {"key":1,"reply":{"Called":{"Ok":[1]}}}'
read -r b"#,
        )
    }));
    let inbox = channel.carried.inbox.clone();
    let check = inbox.clone();
    let (tell, told) = mpsc::channel();
    channel.set_wake(Some(Arc::new(move || {
        let _ = tell.send(check.wake.try_lock().is_ok());
    })));
    channel.ask(call(1));
    let (ready, _) = inbox
        .available
        .wait_timeout_while(inbox.lock(), Duration::from_secs(3), |wake| {
            wake.notices.is_empty()
        })
        .unwrap();
    assert_eq!(ready.notices.len(), 1);
    drop(ready);
    channel.arm(false);
    assert_eq!(told.recv_timeout(Duration::from_secs(1)), Ok(true));
    channel.begin_pump(true);
    assert_eq!(
        channel.receive(Duration::ZERO),
        [(call(1).capability, Reply::Called(Ok(vec![1])))]
    );
}

/// An app whose sends run one function of `app.ts`, which asks for one address.
struct Sends {
    state: crate::state::State<exact_core_engine::CoreEngine>,
    carried: Option<Hostless>,
    faults: Faults,
    key: u64,
}

impl Sends {
    fn open(before_data: bool, fixture: &str) -> Self {
        use crate::api::Op;
        use exact_js_ibex_compile::{compile_bundle, BundleInput};

        const SCRIPT: &str = r#"import { fetch } from "exact:http";
function load() { return fetch("https://api.example.test/item"); }
export { load };"#;
        let app = r#"component App:
  mutation first as shape string
  mutation second as shape string
  action one:
    send first = load()
  action two:
    send second = load()
  view:
    column:
      button("One", press=one, testId="one")
      button("Two", press=two, testId="two")
"#;
        let dir = tempfile::tempdir().unwrap();
        std::fs::write(dir.path().join("app.contract"), app).unwrap();
        let range = SCRIPT.rfind("export {").unwrap()..SCRIPT.len();
        let binding = [("load".into(), "load".into())];
        let bundle = BundleInput::admit(SCRIPT, range.clone(), &binding)
            .unwrap()
            .with_http();
        let module = compile_bundle("app.ts", &bundle, Some(range))
            .unwrap()
            .with_fetch_grants(&["net.fetch https://api.example.test".into()]);

        let script = script(&contract::compile(app).unwrap(), module.bytes, None, None).unwrap();
        let run = |hear| Running::Script(crate::scripts::Scripts::new(script, vec![], hear));
        let engine = crate::calling(dir.path()).unwrap();
        let make = Box::new(|| unreachable!("the test never reopens"));
        let mut state = crate::state::State::new(engine, make, None, "s".into());
        let faults = Faults::default();
        let case = contract::tests(&format!("test \"a\":\n  {fixture}\n")).unwrap();
        assert!(faults.lock().arm(&case[0].steps[0]));
        faults.lock().before_data = before_data;
        state.enable_test_work(&faults.lock());
        state.handle(Op::Open("/".into())).unwrap();
        Self {
            state,
            carried: Some(inline_carrier(run, mpsc::channel().0)),
            faults,
            key: 0,
        }
    }

    fn run(&mut self, op: crate::api::Op) -> crate::api::Answer {
        let answer = self.state.handle(op).unwrap();
        self.ask();
        answer
    }

    fn ask(&mut self) {
        let faults = Some(&self.faults);
        ask(&mut self.state, &mut self.carried, &mut self.key, faults);
    }

    fn press(&mut self, test_id: &str) {
        use crate::api::{Answer, Op};
        use exact_engine_api::{Answered, Event, Question, Verdict};
        let test_id = test_id.into();
        let find = Op::Sync(Question::Find { test_id });
        let Answer::Answered(Answered::Node(Some(node))) = self.run(find) else {
            panic!("no button");
        };
        let pressed = self.run(Op::Input(Event::Press { node }));
        assert!(matches!(pressed, Answer::Verdict(Verdict::Accepted)));
    }

    fn answers(&mut self) -> Vec<Reply> {
        let carried = self.carried.as_mut().unwrap();
        let answers = carried.receive(Duration::ZERO, |_| true).into_iter();
        answers.map(|(_, reply)| reply).collect()
    }
}

fn every_fetch() -> crate::api::ReplySelector {
    crate::api::ReplySelector::Fetch("https://".into(), None)
}

/// One function waits in `fetch` with a send behind it. A newer send of either cancels the
/// older call, which never gets an answer.
#[test]
fn a_cancelled_script_call_leaves_nothing_behind() {
    let mut app = Sends::open(false, r#"answer fetch "https://" with 200 "ok""#);
    app.run(crate::api::Op::TestDefer(every_fetch()));
    for (test_id, pending) in [("one", 1), ("two", 2), ("two", 2), ("one", 2)] {
        app.press(test_id);
        let carried = app.carried.as_ref().unwrap();
        let slots = carried.inbox.lock().slots.len();
        assert_eq!((carried.sent.len(), slots), (pending, pending), "{test_id}");
    }
    assert_eq!(app.key, 4);
}

#[test]
fn a_failed_script_request_waits_for_the_data_and_then_for_its_deferral() {
    use crate::api::{Op, Until};

    let mut app = Sends::open(true, r#"fail fetch "https://" times 1"#);
    app.press("one");
    assert_eq!(app.answers(), []);
    app.run(Op::TestDefer(every_fetch()));
    app.state.release_data(&Until::TestData, &app.faults);
    app.ask();
    assert_eq!(app.answers(), []);
    app.run(Op::TestRelease {
        selector: every_fetch(),
        times: None,
    });
    let answers = app.answers();
    assert!(
        matches!(answers.as_slice(), [Reply::Called(Err(_))]),
        "{answers:?}"
    );
}

/// Records what the session serves.
struct Served(Arc<Mutex<Vec<Need>>>);

impl SourceHost for Served {
    fn give(&mut self, need: Need) -> Given {
        self.0.lock().unwrap().push(need);
        Given::Kept
    }
}

/// The query of `app` asks to keep a secret only after a press of `leave`, which cancels it.
/// The host must not hear of it, and a reopen of the checkpoint before the press must ask again.
fn a_cancelled_query_keeps_nothing(app: &str) {
    use crate::api::{Answer, Op};
    use crate::SessionEngine as _;
    use exact_engine_api::{Answered, Event, Question, Verdict};

    let dir = tempfile::tempdir().unwrap();
    let at = dir.path().to_owned();
    let file = |name: &str| std::fs::read_to_string(at.join(name)).unwrap_or_default();
    std::fs::write(at.join("app.contract"), app).unwrap();
    let engine = crate::calling(&at).unwrap();
    let script = format!(
        r#"cd '{}'; read -r line; echo "$line" > asked
until test -e left; do sleep 0.01; done
echo 'exact-carrier needs [1,{{"keep":[["token","late"]]}}]'
while read -r line; do case "$line" in given*) echo "$line" > given;; *) echo "$line" >> asked;; esac; done"#,
        at.display()
    );
    let served = Arc::<Mutex<Vec<Need>>>::default();
    let starts: Starts = Box::new(move || shell(&script));
    let carried = Hostless::new(Ok(starts), CarrierStarts::default());
    let carried = carried.serving(Served(served.clone()));
    let (tell, told) = mpsc::channel();
    arm_session(&carried, tell);
    let again = at.clone();
    let make = Box::new(move || crate::calling(&again));
    let mut local = crate::Local {
        state: crate::state::State::new(engine, make, None, "s".into()),
        carried: Some(carried),
        key: 0,
    };
    let until = |local: &mut crate::Local<_>, done: &dyn Fn() -> bool| {
        let end = Instant::now() + Duration::from_secs(20);
        while !done() {
            assert!(Instant::now() < end, "{}", file("asked"));
            if let Ok(msg) = told.recv_timeout(Duration::from_millis(5)) {
                local.wake(msg);
                local.settle(None);
            }
        }
    };
    local.handle(Op::Open("/".into())).unwrap();
    local.settle(None);
    let before = local.checkpoint();
    until(&mut local, &|| !file("asked").is_empty());
    let test_id = "leave".into();
    let Ok(Answer::Answered(Answered::Node(Some(node)))) =
        local.handle(Op::Sync(Question::Find { test_id }))
    else {
        panic!("no button");
    };
    let pressed = local.handle(Op::Input(Event::Press { node })).unwrap();
    assert!(
        matches!(pressed, Answer::Verdict(Verdict::Accepted)),
        "{pressed:?}"
    );
    local.settle(None);
    std::fs::write(at.join("left"), "").unwrap();
    until(&mut local, &|| !file("given").is_empty());
    assert_eq!(*served.lock().unwrap(), []);
    assert_eq!(file("given"), "given \"dropped\"\n");
    let asked = local.key;
    local.handle(Op::Reopen(before)).unwrap();
    local.settle(None);
    assert_eq!(local.key, asked + 1, "the reopened query is asked again");
    until(&mut local, &|| {
        file("asked").lines().count() as u64 == asked + 1
    });
}

#[test]
fn a_query_whose_argument_changed_keeps_nothing() {
    a_cancelled_query_keeps_nothing(
        r#"component App:
  state n = 1
  resource held = hold(n) as shape string
  action leave:
    n = 2
  view:
    column:
      button "Leave" press=leave testId="leave"
      text `${held}`
"#,
    );
}

#[test]
fn a_query_that_navigation_ended_keeps_nothing() {
    a_cancelled_query_keeps_nothing(
        r#"routes nav:
  home "/":
    detail "/detail"
component App:
  resource held = hold(1) as shape string when top(nav).name == "home"
  action leave:
    nav = push(nav, "/detail")
  view:
    column:
      button "Leave" press=leave testId="leave"
      match held:
        Ok(value):
          text value
        _:
          text "none"
"#,
    );
}
