use super::*;
use std::os::unix::net::UnixDatagram;
use std::sync::{mpsc, Arc};

const BOUND: Duration = Duration::from_secs(10);

fn fixture(name: &str, contract: &str) -> caltrain::Scratch {
    let fixture = staged_fixture(name);
    fs::write(fixture.0.join("app/app.contract"), contract).unwrap();
    fixture
}

fn watch(host: &mut Ios) -> mpsc::Receiver<()> {
    let (post, posted) = mpsc::channel();
    host.set_carrier_wake(Some(Arc::new(move || {
        let _ = post.send(());
    })));
    let open = host.record_event(Record::OpenLive("/".into()));
    assert!(matches!(open, Ok((Answered::Opened(Ok(_)), _))), "{open:?}");
    posted
}

// Only a notice may drive the listener until the carrier has answered.
fn greeting(host: &mut Ios, posted: mpsc::Receiver<()>, expected: &str) {
    posted
        .recv_timeout(BOUND)
        .expect("no notice for the one-shot greeting");
    host.carrier_notice().unwrap();
    while host.carrier.as_ref().unwrap().pending() {
        posted
            .recv_timeout(BOUND)
            .expect("no answer from the carrier");
        host.carrier_notice().unwrap();
    }
    shown(host, "greeting", expected);
}

pub(super) fn retry_a_failed_timer_notice(device: &str) {
    let fixture = fixture(
        "retry",
        include_str!("../tests/support/retry-notice.contract"),
    );
    let scratch = caltrain::Scratch::new();
    let mut host = launch_fixture(&scratch, "retry", &fixture.0.join("app"), device);
    let posted = watch(&mut host);
    let path = host.socket.with_extension("wake");
    let away = path.with_extension("away");
    fs::rename(&path, &away).unwrap();
    let failed = host.witness.with_extension("notice");
    fs::write(&failed, []).unwrap();
    let start = host.exchange(&Record::Press("start".into()));
    assert!(
        matches!(
            start,
            Ok(Answered::Input {
                verdict: Verdict::Accepted,
                ..
            })
        ),
        "{start:?}"
    );
    let until = Instant::now() + BOUND;
    while fs::metadata(&failed).unwrap().len() == 0 {
        assert!(Instant::now() < until, "the first send did not fail");
        std::thread::sleep(Duration::from_millis(50));
    }
    fs::rename(away, path).unwrap();
    greeting(&mut host, posted, "Hello Retry");
}

pub(super) fn a_live_read_arms_a_timer_from_a_cached_reply(device: &str) {
    let fixture = fixture(
        "cached",
        include_str!("../tests/support/cached-timer.contract"),
    );
    let scratch = caltrain::Scratch::new();
    let mut host = launch_fixture(&scratch, "cached", &fixture.0.join("app"), device);
    let posted = watch(&mut host);
    // Each HTTP release also sends a notice. Consume it before answering that request.
    for title in ["First", "Second"] {
        posted.recv_timeout(BOUND).expect("no HTTP release");
        host.carrier_notice().unwrap();
        let Answered::Requests(work) = host.exchange(&Record::Requests).unwrap() else {
            panic!("expected the HTTP request for {title}")
        };
        let [request] = work.as_slice() else {
            panic!("expected one request for {title}, got {work:?}")
        };
        let reply = host.exchange(&Record::Reply {
            capability: request.capability.clone(),
            reply: Reply::Response {
                status: 200,
                headers: vec![("Cache-Control".into(), "max-age=600".into())],
                body: serde_json::to_vec(&json!({"title": title})).unwrap(),
            },
        });
        assert!(
            matches!(reply, Ok(Answered::Replied(Verdict::Accepted))),
            "{reply:?}"
        );
    }
    // The timer requested the first URL again. Only the read takes the cached response.
    posted
        .recv_timeout(BOUND)
        .expect("no return to the first URL");
    host.carrier_notice().unwrap();
    shown(&mut host, "message", "Waiting");
    greeting(&mut host, posted, "Hello First");
}

pub(super) fn live_timer_calls_arrive_without_input(device: &str) {
    use exact_session::api::{Code, Until};

    let fixture = fixture(
        "live-timer",
        include_str!("../tests/support/live-timer.contract"),
    );
    let scratch = caltrain::Scratch::new();
    fs::create_dir_all(&scratch.0).unwrap();
    let path = scratch.0.join("hold");
    let gate = UnixDatagram::bind(&path).unwrap();
    gate.set_read_timeout(Some(BOUND)).unwrap();
    let (output, presented) = mpsc::channel();
    let probe = Arc::new(carrier::IdleProbe {
        presented: output,
        wakes: Default::default(),
        seed: Default::default(),
    });
    let session = CallsSession::start(
        &scratch,
        &fixture,
        "live-timer",
        device,
        ("EXACT_TEST_HOLD_GREET", path.into_os_string()),
        move |carrier| carrier.idle = Some(probe.clone()),
    );
    let Ok(Said::Handle(handle)) = session.client.call(Op::StartLiveOpen {
        host: "ios".into(),
        url: "/".into(),
    }) else {
        panic!("expected the open handle")
    };
    // The first open on a machine also builds the fixture and its carrier.
    session.opened(handle.handle, 1_800_000);
    // The open and each timer turn release `greet`, whose answer releases `nearest`.
    let mut answers = 0;
    let started = Instant::now();
    while answers < 6 {
        presented
            .recv_timeout(BOUND.saturating_sub(started.elapsed()))
            .unwrap_or_else(|_| panic!("{answers} answers reached the app without an operation"));
        answers += 1;
    }

    // The fourth greeting is the last. A pause here cannot let another timer replace it.
    let (_, carrier) = gate.recv_from(&mut [0]).expect("no held greeting");
    let shows = |text: &str, within_ms| {
        let started = Instant::now();
        let held = session.client.call(Op::Wait {
            until: Until::Shows {
                test_id: "first".into(),
                text: text.into(),
            },
            within_ms,
            host: Some("ios".into()),
        });
        (held, started.elapsed())
    };
    let (waiting, _) = shows("Waiting", 7_000);
    assert!(matches!(waiting, Ok(Said::Held(_))), "{waiting:?}");
    let (early, elapsed) = shows("Hello Replacement", 300);
    assert!(
        matches!(&early, Err(refused) if refused.code == Code::Missed),
        "{early:?}"
    );
    assert!(elapsed < Duration::from_millis(900), "{elapsed:?}");
    gate.send_to(b"r", carrier.as_pathname().unwrap()).unwrap();
    let (answered, _) = shows("Hello Replacement", 9_000);
    assert!(matches!(answered, Ok(Said::Held(_))), "{answered:?}");
}
