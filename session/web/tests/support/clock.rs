//! `exact clock web` moves the clock of an open page (LLP 1172.025 A2a).
use super::*;
use std::time::{Duration, Instant, SystemTime};

const HOUR: f64 = 3_600_000.;

/// `NOW` is the time of the launch. The long timers leave a slow machine an hour to reach the step.
const APP: &str = r#"routes nav:
  home "/"
  other "/other"

type Clock = { epochAtZero: number }

component App:
  resource wall = exactTime() as shape Clock
  state log = ""
  state read = -1
  mutation answered as shape number then landed
  task soon mount:
    after(20, quick)
  task second mount:
    after(3600010, late)
  task first mount:
    after(3600000, ask)
  task last mount:
    after(9000000, end)
  action quick:
    log = log + "q"
  action ask:
    log = log + "a"
    send answered = echo(7)
  action landed:
    log = log + `${answered ?? 0}`
  action late:
    log = log + "l"
  action end:
    log = log + "e"
  action stamp:
    read = wall.epochAtZero + performanceNow()
  view:
    column:
      text log testId="log"
      text `${read}` testId="read"
      button "Stamp" press=stamp testId="stamp"
      time datetime=NOW format="relative"
"#;

/// `ask` ends an older `wait` at once, and answers later.
const MODULE: &str = r#"class Older { static end = () => {}; }
async function later() {
  const { port1, port2 } = new MessageChannel();
  for (let n = 0; n < 5000; n++) await new Promise<void>(resolve => {
    port1.onmessage = () => resolve();
    port2.postMessage(n);
  });
  port1.close();
}
export async function echo(n: number) { return n; }
export async function wait(n: number) {
  await new Promise<void>(resolve => { Older.end = resolve; });
  return n;
}
export async function ask(n: number) {
  Older.end();
  await later();
  return n;
}
export async function rows(after: string, asked: number) {
  await later();
  return { items: [String(asked)], next: null };
}
"#;

fn launch(seed: &str, source: &str) -> Running {
    launch_with(seed, source, "")
}

/// `more` continues `app.json`.
fn launch_with(seed: &str, source: &str, more: &str) -> Running {
    let app = tempfile::tempdir().unwrap();
    let now = SystemTime::UNIX_EPOCH.elapsed().unwrap().as_millis();
    let source = source.replace("NOW", &now.to_string());
    let manifest =
        format!(r#"{{"name":"Clock","app":{{"id":"org.example.clock","name":"Clock"}}{more}}}"#);
    for (name, text) in [
        ("app.contract", source.as_str()),
        ("app.json", &manifest),
        ("app.ts", MODULE),
    ] {
        std::fs::write(app.path().join(name), text).unwrap();
    }
    let mut run = Running::app(seed, app.path());
    run.host.send(Record::Open("/".into())).result.unwrap();
    run
}

impl Running {
    fn clock(&mut self, by_ms: Option<f64>) -> f64 {
        let answer = self.host.send(Record::Clock { by_ms }).result.unwrap();
        let Answered::Clocked { now_ms } = answer else {
            panic!("{answer:?}");
        };
        now_ms
    }
    fn shown(&mut self, id: &str) -> String {
        let answer = self.host.send(Record::Texts(id.into())).result.unwrap();
        let Answered::Texts(texts) = answer else {
            panic!("{answer:?}");
        };
        texts.concat()
    }
    fn label(&mut self) -> Value {
        self.probe("document.querySelector('time')?.textContent??null")
    }
    /// The label counts minutes on a slow machine.
    fn recent(&mut self) -> bool {
        let label = self.label();
        label == "now" || label.as_str().is_some_and(|text| text.contains("min"))
    }
    /// Leave the document, and wait for the label that the next one shows.
    fn arrive(&mut self, leave: &str) -> Value {
        let before = self.probe("self.exactSessionDocument");
        self.probe(&format!("(setTimeout(()=>{{{leave}}}),true)"));
        let limit = Instant::now() + Duration::from_secs(30);
        loop {
            std::thread::sleep(Duration::from_millis(50));
            // The browser refuses a read while it changes documents.
            let read = json!({"probe":"[self.exactSessionDocument,document.querySelector('time')?.textContent]"});
            exact_session::api::send(&mut self.host.input, &read).unwrap();
            let answer = self.host.read().unwrap();
            let [document, label] = [0, 1].map(|i| answer["result"]["Ok"][i].clone());
            if label.is_string() && document != before {
                return label;
            }
            assert!(Instant::now() < limit, "no document arrived: {answer}");
        }
    }
}

/// What the page got wrong on the way.
fn journey(seed: &str) -> Vec<&'static str> {
    let mut wrong = vec![];
    let mut run = launch(seed, APP);
    let mut check = |fine: bool, what| {
        if !fine {
            wrong.push(what);
        }
    };
    let bound = if seed == "clock-held" { 1 } else { 30 };
    let limit = Instant::now() + Duration::from_secs(bound);
    while run.shown("log") != "q" && Instant::now() < limit {
        std::thread::sleep(Duration::from_millis(50));
    }
    check(run.shown("log") == "q", "a timer runs in real time");
    check(run.recent(), "the page starts at the real time");

    check(run.clock(Some(HOUR / 2.)) == HOUR / 2., "the reading");
    check(run.shown("log") == "q", "no timer is early");
    run.host.send(Record::Press("stamp".into())).result.unwrap();
    check(run.shown("read") == "1800000", "the time in the app");
    check(run.clock(Some(HOUR / 2. + 10.)) == HOUR + 10., "the sum");
    check(run.shown("log") == "qa7l", "a reply lands between timers");
    check(run.label() == "1 hr. ago", "a relative time moves");

    let settled = run.clock(None);
    check(
        run.shown("log") == "qa7le",
        "settle reaches the next deadline",
    );
    check(
        (2. * HOUR..=2.5 * HOUR).contains(&settled),
        "settle stops at the deadline",
    );
    check(run.clock(None) == settled, "settle without a deadline");

    let label = json!("3 hr. ago");
    check(run.clock(Some(HOUR / 2.)) == settled + HOUR / 2., "later");
    check(run.arrive("location.reload()") == label, "a reload");
    check(run.arrive("location.href='/other'") == label, "a document");
    run.host.send(Record::Relaunch).result.unwrap();
    run.host.send(Record::Open("/".into())).result.unwrap();
    check(run.recent(), "a relaunch starts over");
    run.host.send(Record::Close).result.unwrap();
    wrong
}

#[test]
fn the_clock_moves_an_open_page() {
    assert_eq!(journey(""), Vec::<&str>::new());
}

#[test]
fn seeded_clock_faults_are_found() {
    std::thread::scope(|scope| {
        for (seed, found) in [
            ("clock-order", "a reply lands between timers"),
            ("clock-date", "a relative time moves"),
            ("clock-reload", "a reload"),
            ("clock-held", "a timer runs in real time"),
            ("clock-any-timer", "settle without a deadline"),
        ] {
            scope.spawn(move || {
                let wrong = journey(seed);
                assert!(wrong.contains(&found), "{seed}: {wrong:?}");
            });
        }
    });
}

#[test]
fn a_document_that_the_browser_puts_back_follows_the_clock() {
    for (seed, label) in [("clock-back", "2 hr. ago"), ("clock-return", "1 hr. ago")] {
        let mut run = launch(seed, APP);
        run.clock(Some(HOUR));
        run.arrive("location.href='/other'");
        run.clock(Some(HOUR));
        assert_eq!(run.arrive("history.back()"), label, "{seed}");
        run.host.send(Record::Close).result.unwrap();
    }
}

#[test]
fn a_refused_timer_stops_the_clock() {
    let source = r#"component App:
  state broken = false
  state ticks = 0
  derive score = broken ? 1e308 + 1e308 : 1
  task fault mount:
    after(3600000, damage)
  task beat mount:
    every(2000000, tick)
  action damage:
    broken = true
  action tick:
    ticks = ticks + 1
  view:
    text `${score} ${ticks}` testId="score"
"#;
    let mut run = launch("", source);
    let step = Record::Clock {
        by_ms: Some(3. * HOUR),
    };
    let refusal = run.host.send(step).result.unwrap_err();
    assert_eq!(refusal.id, "session.refused");
    assert!(
        refusal.message.starts_with("clock `+10800000`: "),
        "{refusal:?}"
    );
    assert_eq!(run.shown("score"), "1 1");
    let now = run.clock(Some(0.));
    assert!((HOUR / 2. ..=HOUR).contains(&now), "{now}");
    // One step runs each turn of an interval.
    run.clock(Some(HOUR));
    assert_eq!(run.shown("score"), "1 3");
    run.host.send(Record::Close).result.unwrap();
}

#[test]
fn settle_reaches_the_limit_of_a_request_and_the_next_ask_of_a_live_read() {
    let source = r#"source slow() -> number:
  url "https://api.example.com/slow"
  timeout 20000
source fresh() -> number:
  url "https://api.example.com/fresh"
  live
component App:
  resource late = slow() as shape number
  resource count = fresh() as shape number
  view:
    text `${failed(late)} ${count}` testId="state"
"#;
    let mut run = launch("", source);
    let requests = |run: &mut Running| {
        let Ok(Answered::Requests(work)) = run.host.send(Record::Requests).result else {
            panic!("expected requests");
        };
        work
    };
    let targets = |run: &mut Running| {
        let work = requests(run).into_iter();
        work.map(|w| w.target).collect::<Vec<_>>()
    };
    assert_eq!(targets(&mut run), ["late", "count"]);
    let ask = requests(&mut run).pop().unwrap();
    let reply = Completion::Response {
        status: 200,
        headers: vec![],
        body: b"3".to_vec(),
    };
    let answer = run.host.send(Record::Reply {
        capability: ask.capability,
        reply,
    });
    assert!(answer.result.is_ok(), "{answer:?}");
    assert_eq!(run.shown("state"), "false 3");
    assert!(run.clock(None) <= 1000.);
    assert_eq!(targets(&mut run), ["late", "count"]);
    assert!(run.clock(None) <= 20_000.);
    assert_eq!(run.shown("state"), "true 3");
    assert_eq!(targets(&mut run), ["count"]);
    run.host.send(Record::Close).result.unwrap();
}

/// Each timer starts a call that takes a while, and the next is due 10 ms later.
#[test]
fn a_step_waits_for_each_call_that_a_timer_started() {
    let source = r#"type Rows = { items: string[9], next: string? }

component App:
  state log = ""
  state asked = 0
  mutation older as shape number then ended
  mutation newer as shape number then answered
  resource feed = rows(cursor ?? "", asked)
    pages cursor: string
    next page => page.next
    limit 2
    as shape Rows
  derive shown = feed.map(page => page.items).flat().join("")
  task second mount:
    after(3600000, again)
  task third mount:
    after(3600010, reload)
  task fourth mount:
    after(3600020, late)
  action start:
    send older = wait(1)
  action again:
    send newer = ask(2)
  action ended:
    log = log + "w"
  action answered:
    log = log + "a"
  action reload:
    log = log + `r${shown}`
    asked = 1
  action late:
    log = log + `l${shown}`
  view:
    column:
      text log testId="log"
      text shown testId="shown"
      button "Start" press=start testId="start"
"#;
    let mut run = launch("", source);
    let limit = Instant::now() + Duration::from_secs(30);
    while run.shown("shown") != "0" && Instant::now() < limit {
        std::thread::sleep(Duration::from_millis(50));
    }
    run.host.send(Record::Press("start".into())).result.unwrap();
    run.clock(Some(HOUR + 20.));
    assert_eq!(run.shown("log"), "war0l1");
    run.host.send(Record::Close).result.unwrap();
}

#[test]
fn a_step_waits_for_a_call_of_a_package() {
    let app = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../apps/web-fixture/package-call");
    let mut run = Running::app("", &app);
    run.host.send(Record::Open("/".into())).result.unwrap();
    run.probe(
        "Permissions.prototype.query=async()=>{const {port1,port2}=new MessageChannel();\
         for(let n=0;n<5000;n++)await new Promise(r=>{port1.onmessage=r;port2.postMessage(n);});return {state:'prompt'};}",
    );
    run.clock(Some(HOUR + 10.));
    assert_eq!(run.shown("log"), "al");
    run.host.send(Record::Close).result.unwrap();
}

#[test]
fn a_step_ends_at_its_limits() {
    let source = r#"component App:
  state n = 0
  mutation open as shape number
  task hang mount:
    after(3600000, call)
  task beat mount:
    every(1000, tick)
  action call:
    send open = wait(1)
  action tick:
    n = n + 1
  view:
    column:
      text (pending(open) ? "waits" : "none") testId="open"
      text `${n}` testId="n"
"#;
    // This seed gives a call 50 ms.
    let mut run = launch("clock-call-limit", source);
    run.clock(Some(HOUR));
    assert_eq!(run.shown("open"), "waits");
    let before: u32 = run.shown("n").parse().unwrap();
    let step = Record::Clock {
        by_ms: Some(2. * HOUR),
    };
    let refusal = run.host.send(step).result.unwrap_err();
    assert_eq!(refusal.id, "session.refused");
    assert!(refusal.message.contains("4096 timer fires"), "{refusal:?}");
    let fired = run.shown("n").parse::<u32>().unwrap() - before;
    assert!((4096..7200).contains(&fired), "{fired}");
    run.host.send(Record::Close).result.unwrap();
}

/// A task counts real time too. An input goes on from the last time that a task read.
#[test]
fn inputs_and_tasks_read_one_clock() {
    let source = r#"component App:
  state running = false
  state started = -1
  state elapsed = 0
  state stopped = -1
  task beat when running:
    every(20, tick)
  action tick:
    elapsed = performanceNow() - started
  action start:
    started = performanceNow()
    running = true
  action stop:
    stopped = performanceNow() - started
    running = false
  view:
    column:
      text `${started}` testId="started"
      text `${elapsed}` testId="elapsed"
      text `${stopped}` testId="stopped"
      time datetime=NOW format="relative"
      button "Start" press=start testId="start"
      button "Stop" press=stop testId="stop"
"#;
    let mut run = launch("", source);
    let read = |run: &mut Running, id| run.shown(id).parse::<f64>().unwrap();
    let limit = Instant::now() + Duration::from_secs(30);
    while run.probe("performance.now()").as_f64() < Some(1000.) && Instant::now() < limit {
        std::thread::sleep(Duration::from_millis(50));
    }
    // The steps before the first reading count in the document that saw them, not after a reload.
    run.clock(Some(5000.));
    for moved in [5000., 0.] {
        if moved == 0. {
            run.arrive("location.reload()");
            run.host.send(Record::Open("/".into())).result.unwrap();
        }
        let pressed = Instant::now();
        run.host.send(Record::Press("start".into())).result.unwrap();
        while read(&mut run, "elapsed") == 0. && Instant::now() < limit {
            std::thread::sleep(Duration::from_millis(20));
        }
        let elapsed = read(&mut run, "elapsed");
        let passed = pressed.elapsed().as_secs_f64() * 1000.;
        assert_eq!(read(&mut run, "started"), moved);
        assert!((20. ..=passed).contains(&elapsed), "{elapsed} of {passed}");

        run.clock(Some(10_000.));
        run.host.send(Record::Press("stop".into())).result.unwrap();
        let passed = 10_000. + pressed.elapsed().as_secs_f64() * 1000.;
        let [elapsed, stopped] = ["elapsed", "stopped"].map(|id| read(&mut run, id));
        assert!(elapsed >= 10_000., "{elapsed}");
        assert!(
            (elapsed..=passed).contains(&stopped),
            "{stopped}, {elapsed} of {passed}"
        );
    }
    run.host.send(Record::Close).result.unwrap();
}

#[test]
fn a_step_goes_on_after_a_stream_ends() {
    let source = r#"type Event = { text: string }
source room() -> Event:
  origin serving
  url "/events"
component App:
  state log = ""
  resource event = room() as shape Event?
  task last mount:
    after(3600000, late)
  action record:
    log = log + "r"
  action late:
    log = log + "l"
  view:
    text `${failed(event)} ${log}` testId="state"
"#;
    let stream = r#","event_streams":{"event":{"on_event":"record","idle_ms":60000}}"#;
    let mut run = launch_with("", source, stream);
    run.clock(Some(60_000.));
    assert_eq!(run.shown("state"), "true ");
    run.clock(None);
    assert_eq!(run.shown("state"), "true l");
    run.host.send(Record::Close).result.unwrap();
}

/// The keyed read asks again in the first task, and the second task reads its answer.
#[test]
fn a_step_waits_for_a_keyed_read() {
    let source = r#"component App:
  state keys = [1]
  state log = ""
  resource answers = ask(n) for n in keys as shape number
  task first mount:
    after(3600000, change)
  task second mount:
    after(3600010, late)
  action change:
    keys = [2]
  action late:
    log = answers.map(n => `${n}`).join(",")
  view:
    text log testId="log"
"#;
    let mut run = launch("", source);
    run.clock(Some(HOUR + 10.));
    assert_eq!(run.shown("log"), "2");
    run.host.send(Record::Close).result.unwrap();
}

#[test]
fn a_timer_that_throws_a_string_stops_the_clock() {
    let source = "component App:\n  view:\n    text \"Ready\" testId=\"state\"\n";
    let mut run = launch("", source);
    run.probe(
        "(self.late=0,setTimeout(()=>{throw 'gone'},3600000),setTimeout(()=>late++,7200000),true)",
    );
    let step = Record::Clock {
        by_ms: Some(3. * HOUR),
    };
    let refusal = run.host.send(step).result.unwrap_err();
    assert_eq!(refusal.message, "clock `+10800000`: gone");
    assert!(run.clock(Some(0.)) <= HOUR);
    assert_eq!(run.probe("late"), 0);
    run.host.send(Record::Close).result.unwrap();
}

/// A document that the browser puts back can be hours behind the clock.
#[test]
fn an_overdue_interval_fires_once() {
    let source = "component App:\n  view:\n    text \"Ready\" testId=\"state\"\n";
    let mut run = launch("", source);
    run.probe(
        "(self.beats=0,setInterval(()=>beats++,600000),exactSessionClock.follow(7200000),true)",
    );
    let limit = Instant::now() + Duration::from_secs(30);
    while run.probe("beats") == 0 && Instant::now() < limit {
        std::thread::sleep(Duration::from_millis(20));
    }
    // A timer without a delay runs after each one that is already due.
    run.probe("(setTimeout(()=>setTimeout(()=>self.passed=true,20),20),true)");
    while run.probe("self.passed??false") == false && Instant::now() < limit {
        std::thread::sleep(Duration::from_millis(20));
    }
    assert_eq!(run.probe("beats"), 1);
    run.host.send(Record::Close).result.unwrap();
}

/// A browser timer waits at most 2,147,483,647 ms.
#[test]
fn settle_reaches_a_deadline_beyond_one_browser_timer() {
    let source = r#"component App:
  state log = ""
  task month mount:
    after(3000000000, late)
  action late:
    log = "l"
  view:
    text log testId="log"
"#;
    let mut run = launch("", source);
    let now = run.clock(None);
    assert_eq!(run.shown("log"), "l", "{now}");
    assert!((2_900_000_000. ..=3_000_000_000.).contains(&now), "{now}");
    run.host.send(Record::Close).result.unwrap();
}
