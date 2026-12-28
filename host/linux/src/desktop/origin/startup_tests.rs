use super::super::tests::{channels, page, Pages};
use super::*;

fn fixture() -> (worker::Channels, Pages) {
    channels(
        LaunchUrl::default(),
        #[cfg(feature = "commands")]
        false,
    )
}

fn refusal(why: Why) -> StartRefused {
    StartRefused {
        name: "notes".into(),
        path: "/private/data/Origin".into(),
        why,
    }
}

fn busy() -> StartRefused {
    refusal(Why::Store(Refused::Store(Refusal::Busy)))
}

#[test]
fn seeded_device_recovery_only_grants_one_busy_retry() {
    let (channels, mut pages) = fixture();
    let mut start = Startup::new(&channels, (540, 480));
    let late = Notify(channels.input.clone());
    channels.input.send(Action::Retry(1)).unwrap();
    late.wake();
    drop(late);
    let silent = refusal(Why::Silent);
    let message = silent.message();
    assert!(start.recover(silent, false).unwrap());
    assert_eq!(page(&mut pages).refusal.unwrap().message, message);
    drop(Notify(channels.input.clone()));
    // The window can change while the refusal is open.
    channels.input.send(Action::Screen(true)).unwrap();
    channels.input.send(Action::Retry(2)).unwrap();
    assert!(start.recover(busy(), false).unwrap());
    assert!(pages.try_recv().is_err());
    assert!(start.seen.full);
    drop(Notify(channels.input.clone()));
    channels.input.send(Action::End).unwrap();
    assert!(!start.recover(busy(), false).unwrap());
    assert_eq!(page(&mut pages).refusal.unwrap().id, 2);
}

#[test]
fn seeded_device_recovery_closes_during_grace_release_and_handoff() {
    for (why, actions, prompted) in [
        (busy(), vec![Action::End], false),
        (
            refusal(Why::Silent),
            vec![Action::Retry(1), Action::Wake, Action::End],
            true,
        ),
        (
            refusal(Why::Silent),
            vec![Action::WriterReleased, Action::Retry(1), Action::End],
            true,
        ),
    ] {
        let (channels, mut pages) = fixture();
        let mut start = Startup::new(&channels, (540, 480));
        for action in actions {
            channels.input.send(action).unwrap();
        }
        assert!(!start.recover(why, false).unwrap());
        assert_eq!(pages.try_recv().is_ok(), prompted);
    }
}

#[test]
fn seeded_device_recovery_respects_the_store_and_launcher() {
    for (why, dev) in [
        (busy(), true),
        (refusal(Why::Silent), true),
        (refusal(Why::Descriptor), false),
        (
            refusal(Why::Store(Refused::Store(Refusal::NotAByteStore))),
            false,
        ),
    ] {
        let (channels, mut pages) = fixture();
        let mut start = Startup::new(&channels, (540, 480));
        let message = why.message();
        channels.input.send(Action::End).unwrap();
        assert_eq!(start.recover(why, dev), Err(message));
        assert!(pages.try_recv().is_err());
    }
    let (channels, mut pages) = fixture();
    let mut start = Startup::new(&channels, (540, 480));
    for error in [
        Refusal::Full,
        Refusal::AccessDenied("denied".into()),
        Refusal::HostFailure("failed".into()),
    ] {
        let why = refusal(Why::Store(Refused::Store(error)));
        let message = why.message();
        channels.input.send(Action::End).unwrap();
        assert!(!start.recover(why, false).unwrap());
        assert_eq!(page(&mut pages).refusal.unwrap().message, message);
    }
}

#[cfg(feature = "script")]
#[test]
fn a_collection_script_knows_the_window_on_its_first_call() {
    use crate::desktop::screen::tests::facts;
    use exact_engine_api::Calls;
    let root = tempfile::tempdir().unwrap();
    let notes = include_str!("../../../../../apps/notes/fixtures/local/app.contract");
    let source = facts::script_source(notes, "Notebook");
    let module =
        "export function theme(s: string, reduced: boolean, full: boolean): string { return s; }";
    std::fs::write(root.path().join("app.ts"), module).unwrap();
    let (app, envelope) = super::super::tests::compiled(root.path(), &source);
    let (mut channels, _pages) = fixture();
    let system = appearance::System {
        dark: true,
        reduced: true,
        ..Default::default()
    };
    for action in [
        Action::Appearance(system),
        Action::Screen(true),
        Action::Size(540, 480),
    ] {
        channels.input.send(action).unwrap();
    }
    let size = first_size(&channels.events, &mut channels.seen)
        .unwrap()
        .unwrap();
    let font = facts::font();
    let mut start = Startup::new(&channels, size);
    let mut session = start
        .connect(&app, envelope, root.path().join("Origin"), font, false)
        .unwrap()
        .unwrap();
    start
        .open(&mut session.engine.0, &WallPoll::start(wall::read).unwrap())
        .unwrap();
    turn(&mut session);
    let calls = session.engine.0.take_calls();
    let notify = channels.input.clone();
    drain(
        session.begin_close(move || {
            let _ = notify.send(Action::Wake);
        }),
        &channels.events,
    )
    .unwrap();
    facts::check_first_call(calls);
}
