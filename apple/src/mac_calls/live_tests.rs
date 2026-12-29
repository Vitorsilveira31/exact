//! The Mac worker with a live data source that streams from a thread of its own.
use super::*;
use std::sync::{atomic::AtomicU64, mpsc::channel};
use std::time::Duration;

/// Each step waits until the one before was read, so a lost wake stops the source.
#[no_mangle]
fn exact_open_queries(wake: QueryWake) -> Queries {
    let latest = Arc::new(AtomicU64::new(0));
    let feed = latest.clone();
    let (read, reads) = channel();
    thread::spawn(move || {
        for (step, ()) in (1..=3).zip(reads) {
            feed.store(step, Ordering::SeqCst);
            wake();
        }
        // A thread that never ends keeps its wake.
        loop {
            thread::park();
        }
    });
    Box::new(move |source, args, waits| {
        if source == "hold" {
            // The first query lasts until the session no longer waits for it.
            let first = exact_plan::Value::list(vec![exact_plan::Value::Number(1.)]).to_bytes();
            let end = std::time::Instant::now() + Duration::from_secs(20);
            while args == first && waits() && std::time::Instant::now() < end {
                thread::sleep(Duration::from_millis(1));
            }
            return Reply::Called(Ok(exact_plan::Value::Bool(waits()).to_bytes()));
        }
        let step = latest.load(Ordering::SeqCst) as f64;
        let _ = read.send(());
        Reply::Called(Ok(exact_plan::Value::Number(step).to_bytes()))
    })
}

unsafe extern "C" fn notify(context: *mut c_void, _refused: bool) {
    let _ = (*context.cast::<mpsc::Sender<()>>()).send(());
}

unsafe extern "C" fn release(context: *mut c_void) {
    drop(Box::from_raw(context.cast::<mpsc::Sender<()>>()));
}

fn started(source: &str) -> (Session, *mut c_void, mpsc::Receiver<()>) {
    let plan = contract::compile(source).unwrap();
    let measure = Box::new(crate::tests::Measured);
    let session = Session::boot::<true>(&plan.encode(), 1, 180., 200., 17., measure).unwrap();
    let (send, wakes) = channel::<()>();
    let context = Box::into_raw(Box::new(send)).cast();
    let raw = unsafe {
        exact_mac_calls_start(
            std::ptr::null(),
            0,
            std::ptr::null(),
            0,
            std::ptr::null(),
            context,
            notify,
            release,
        )
    };
    (session, raw, wakes)
}

#[test]
fn a_query_whose_arguments_changed_is_no_longer_waited_for() {
    let (mut session, raw, wakes) = started(
        r#"component App:
  state n = 1
  resource held = hold(n) as shape bool
  action next:
    n = 2
  view:
    column:
      button "Next" press=next testId="next"
      text `${held}`
"#,
    );
    let pump = |session: &mut Session| unsafe {
        assert!(exact_mac_calls_pump(
            raw,
            std::ptr::from_mut(session).cast()
        ));
    };
    pump(&mut session);
    crate::tests::pressed(&mut session, "next");
    // Only the second query answers that the session waits for it.
    let waited = exact_plan::Value::Bool(true);
    loop {
        pump(&mut session);
        if session.engine().unwrap().engine.resource_by_name("held") == Some(&waited) {
            break;
        }
        wakes
            .recv_timeout(Duration::from_secs(10))
            .expect("the first query ended");
    }
    unsafe { exact_mac_calls_close(raw) };
}

#[test]
fn a_stream_from_a_thread_reaches_the_view() {
    let (mut session, raw, wakes) = started(
        "component App:\n  resource latest = latest() as shape number\n  view:\n    text latest.toString()\n",
    );
    let last = exact_plan::Value::Number(3.);
    loop {
        assert!(unsafe { exact_mac_calls_pump(raw, (&raw mut session).cast()) });
        if session.engine().unwrap().engine.resource_by_name("latest") == Some(&last) {
            break;
        }
        wakes
            .recv_timeout(Duration::from_secs(10))
            .expect("an answer or a wake");
    }
    // An answered query is waited for no more.
    let awaited = unsafe { &(*raw.cast::<Worker>()).awaited };
    assert!(awaited.lock().unwrap().is_empty());
    unsafe { exact_mac_calls_close(raw) };
    // The worker let go of the callback, though the source's thread still has its wake.
    while wakes.recv_timeout(Duration::from_secs(10)).is_ok() {}
    assert_eq!(wakes.try_recv(), Err(mpsc::TryRecvError::Disconnected));
}
