#[path = "../../linux/tests/photos/large.rs"]
mod large;
use super::{
    detail::Detail,
    picture::{still, Decodes},
    web_pictures, Program,
};
use std::sync::{mpsc, Arc};
use std::time::{Duration, Instant};

#[test]
fn seeded_picture_alone_keeps_the_window_notifier() {
    let preview = |view| {
        let source = format!("component App:\n  view:\n    {view}\n");
        let plan = contract::compile(&source).unwrap();
        assert!(plan.fetches.is_empty());
        Program::preview(&plan.encode(), "/").unwrap()
    };
    let text = preview("text \"Offline\"");
    assert!(text.notifier(&(), false).is_none());
    assert!(text.notifier(&(), true).is_some());
    let picture =
        preview(r#"image "https://feed.example/cover" aria-label="Cover" width=20 height=20"#);
    assert!(picture.notifier(&(), false).is_some());
}

#[test]
fn seeded_the_apps_own_jpeg_starts_small_and_can_become_whole() {
    let photo = large::jpeg(4000, 3000);
    let own = |cover| still(&photo, true, &Default::default(), cover).unwrap();
    let first = own(None);
    assert_eq!(
        (first.picture.width, first.held),
        (2000, Some((2000, 1500)))
    );
    let whole = own(Some((4000, 3000)));
    assert_eq!((whole.picture.width, whole.held), (4000, None));
}

#[test]
fn seeded_a_picture_that_a_thread_finishes_while_the_page_asks_is_not_lost() {
    let decodes = Decodes::default();
    let done = decodes.clone();
    let (start, started) = std::sync::mpsc::channel::<String>();
    std::thread::spawn(move || {
        for name in started {
            done.set(name, Some(Err("done".into())));
        }
    });
    for turn in 0..20_000 {
        let name = turn.to_string();
        decodes.set(name.clone(), None);
        start.send(name.clone()).unwrap();
        let since = Instant::now();
        while !matches!(decodes.take(&name), Some(Some(_))) {
            assert!(since.elapsed() < Duration::from_secs(5), "{turn} is lost");
        }
        assert!(decodes.take(&name).is_none(), "{turn} is given twice");
    }
}

#[test]
fn seeded_a_picture_that_no_page_takes_is_dropped() {
    let decodes = Decodes::default();
    let (wake, woken) = mpsc::channel();
    let start = |source: &str, kept| {
        let wake = wake.clone();
        let done = move || wake.send(()).unwrap();
        decodes.start(source.into(), kept, |_| Err("done".into()), done)
    };
    let left = start("left", Duration::ZERO);
    left.join().unwrap();
    assert!(decodes.take("left").is_none(), "it is held for good");
    woken.recv().unwrap();
    start("shown", Duration::MAX);
    woken.recv().unwrap();
    assert!(matches!(decodes.take("shown"), Some(Some(Err(_)))));
}

#[test]
fn seeded_a_photo_that_only_the_page_still_holds_asks_once_for_more() {
    // Nothing listens on this port.
    let url = "http://127.0.0.1:1/photo.jpg";
    let detail = Detail::default();
    detail.drawn(url, (800, 600));
    detail.holds(url, Some((500, 375)));
    assert!(detail.wants(url));
    let (send, woken) = mpsc::channel();
    let wake = Arc::new(move || send.send(()).unwrap());
    let (mut ask, _web) =
        web_pictures::open(Default::default(), detail.clone(), Arc::downgrade(&wake)).unwrap();
    assert!(ask(url).is_none());
    woken.recv_timeout(Duration::from_secs(20)).unwrap();
    assert!(!detail.wants(url));
}
