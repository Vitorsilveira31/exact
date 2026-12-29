//! A Rust data source behind the off-main engine of a Mac app.
use super::*;
use exact_apple_session::mac_calls::{
    exact_mac_calls_close, exact_mac_calls_start, Queries, QueryWake,
};
use exact_plan::Value;
use std::sync::{
    atomic::AtomicU64,
    mpsc::{channel, Receiver, Sender},
};
use std::time::{Duration, Instant};

const LIMIT: Duration = Duration::from_secs(10);

/// `latest` counts on a thread of its own, one step after each answer, so a lost wake stops it.
/// The first `hold` lasts until the session no longer waits for it.
#[no_mangle]
fn exact_open_queries(wake: QueryWake) -> Queries {
    let latest = Arc::new(AtomicU64::new(0));
    let feed = latest.clone();
    let (read, reads) = channel();
    std::thread::spawn(move || {
        for (step, ()) in (1..=3).zip(reads) {
            feed.store(step, Ordering::SeqCst);
            wake();
        }
    });
    let mut answered = false;
    Box::new(move |source, _, waits| {
        let value = if source == "hold" {
            let end = Instant::now() + LIMIT;
            while !answered && waits() && Instant::now() < end {
                std::thread::sleep(Duration::from_millis(1));
            }
            answered = true;
            Value::Bool(waits())
        } else {
            let step = latest.load(Ordering::SeqCst);
            let _ = read.send(());
            Value::Number(step as f64)
        };
        Reply::Called(Ok(value.to_bytes()))
    })
}

unsafe extern "C" fn measure(
    _: *const u8,
    len: usize,
    size: f32,
    _: f32,
    out: *mut exact_scene::Metrics,
) {
    *out = exact_scene::Metrics {
        width: len as f32 * size * 0.5,
        height: size * 1.2,
        baseline: size * 0.8,
    };
}

unsafe extern "C" fn wake(context: *mut c_void) {
    let _ = (*context.cast::<Sender<()>>()).send(());
}

unsafe extern "C" fn notify(context: *mut c_void, _refused: bool) {
    wake(context);
}

unsafe extern "C" fn release(context: *mut c_void) {
    drop(Box::from_raw(context.cast::<Sender<()>>()));
}

/// The window's session and its query worker. Both wake the same turn of main.
struct Window {
    session: *mut c_void,
    calls: *mut c_void,
    wakes: Receiver<()>,
}

impl Window {
    fn open(source: &str) -> Self {
        let plan = contract::compile(source).unwrap().encode();
        let (send, wakes) = channel::<()>();
        let context = || Box::into_raw(Box::new(send.clone())).cast();
        unsafe {
            let session = exact_worker_create_inputs(
                plan.as_ptr(),
                plan.len(),
                1,
                390.,
                700.,
                16.,
                Some(measure),
                ptr::null_mut(),
            );
            exact_worker_set_wake(session, context(), Some(wake), Some(release));
            let none = ptr::null();
            let calls =
                exact_mac_calls_start(none, 0, none, 0, ptr::null(), context(), notify, release);
            Self {
                session,
                calls,
                wakes,
            }
        }
    }

    /// Turn main as `SessionView.take` does, until `shown` is on the screen.
    fn until(&self, shown: &str) -> Box<exact_scene::Revision> {
        let end = Instant::now() + LIMIT;
        loop {
            unsafe {
                assert!(exact_worker_mac_calls_pump(self.calls, self.session));
                let raw = exact_worker_take(self.session);
                if !raw.is_null() {
                    let rev = Box::from_raw(raw.cast::<exact_scene::Revision>());
                    let h = &rev.header;
                    let seen = Acknowledgement::new(h.session, h.revision, h.generation);
                    assert!(exact_worker_acknowledge(self.session, &seen));
                    if std::str::from_utf8(&rev.utf8).unwrap().contains(shown) {
                        return rev;
                    }
                }
            }
            let left = end.saturating_duration_since(Instant::now());
            let woken = self.wakes.recv_timeout(left);
            woken.unwrap_or_else(|_| panic!("nothing woke main before `{shown}`"));
        }
    }
}

impl Drop for Window {
    fn drop(&mut self) {
        unsafe {
            exact_mac_calls_close(self.calls);
            exact_worker_free(self.session);
        }
    }
}

#[test]
fn a_stream_from_a_thread_reaches_a_window_with_an_off_main_engine() {
    let window = Window::open(
        "component App:\n  resource latest = latest() as shape number\n  view:\n    text `step ${latest}`\n",
    );
    window.until("step 3");
}

#[test]
fn an_off_main_engine_stops_waiting_for_a_query_whose_arguments_changed() {
    let window = Window::open(
        r#"component App:
  state n = 1
  resource held = hold(n) as shape bool
  action next:
    n = n + 1
  view:
    column:
      button "Next" press=next
      match held:
        case Ok(v):
          text `waited ${v}`
        _:
          text "waiting"
"#,
    );
    let rev = window.until("waiting");
    let mut nodes = rev.nodes.iter();
    let button = nodes.find(|n| n.flags & exact_scene::flag::PRESSABLE != 0);
    let button = button.expect("the button");
    let target = Target::new(rev.header.revision, button.node, button.generation);
    let mut queued = false;
    unsafe {
        let shown = exact_worker_shown_identity(window.session);
        assert!(exact_worker_press(
            window.session,
            &target,
            shown,
            &mut queued
        ));
        crate::captured::exact_shown_identity_release(shown);
    }
    let since = Instant::now();
    window.until("waited true");
    assert!(since.elapsed() < LIMIT / 2, "the first query held on");
}
