//! A worker session follows its window's scene (LLP 1212.003 D3).
use super::*;

#[test]
fn worker_hides_the_page_on_its_own_queue() {
    let bytes = contract::compile(
        "type Page = { visibilityState: string }\ncomponent App:\n  resource page = exactPage() as shape Page\n  view:\n    text page.visibilityState\n",
    )
    .unwrap()
    .encode();
    unsafe {
        let session = grid_worker(&bytes, 105, 17.);
        let wake = attach_wake(session);
        assert_eq!(revision_texts(&wait_revision(session, &wake)), ["visible"]);
        for (hidden, state) in [(true, "hidden"), (false, "visible")] {
            assert_eq!(exact_worker_window_visibility(session, false, hidden), 0);
            assert_eq!(revision_texts(&wait_revision(session, &wake)), [state]);
        }
        exact_worker_free(session);
    }
}

/// A return moves the next ask without a scene, so only a wake tells main to arm its timer again.
#[test]
fn a_return_to_the_app_wakes_main_for_the_next_ask_of_a_live_read() {
    unsafe extern "C" fn uptime() -> f64 {
        50_000.
    }
    let bytes = contract::compile(
        "source title() -> string:\n  url \"https://rooms.example/title\"\n  live\ncomponent App:\n  resource room = title()\n  view:\n    text room\n",
    )
    .unwrap()
    .encode();
    unsafe {
        let session = grid_worker(&bytes, 106, 17.);
        let wake = attach_wake(session);
        assert!(exact_worker_live_clock(session, uptime));
        wait_revision(session, &wake);
        let worker = &mut *session.cast::<WorkerSession>();
        let ask = worker.work_queue.pop_front().expect("the first ask");
        let reply = Reply::Response {
            status: 200,
            headers: Vec::new(),
            body: b"\"one\"".to_vec(),
        };
        let sent = worker.worker.as_ref().unwrap();
        sent.deliver(ask.capability, reply).unwrap();
        assert_eq!(revision_texts(&wait_revision(session, &wake)), ["one"]);

        let due = || {
            let mut at = 0.;
            let null = ptr::null_mut();
            exact_worker_deadline(session, uptime(), &mut at, null, ptr::null_mut()).then_some(at)
        };
        // The receipt runs a turn of its own.
        worker.worker.as_ref().unwrap().turns(0).unwrap();
        assert!(exact_worker_take(session).is_null());
        assert!(due().expect("the next ask waits") > 50_500.);
        for (hidden, next) in [(true, None), (false, Some(50_000.))] {
            let before = *wake.count.lock().unwrap();
            assert_eq!(exact_worker_window_visibility(session, false, hidden), 0);
            let woken = wake.wait_for_increment(before, Duration::from_secs(5));
            assert!(woken > before, "hidden {hidden}: main was not woken");
            assert!(exact_worker_take(session).is_null());
            assert_eq!(due(), next, "hidden {hidden}");
        }
        exact_worker_free(session);
    }
}
