use super::*;

fn window() -> (Window, gtk4::Overlay, Ground) {
    let window = Window::new();
    let root = gtk4::Overlay::new();
    let ground: Ground = glib::Object::new();
    root.set_child(Some(&ground));
    window.set_child(Some(&root));
    let clock = ground.imp();
    clock.start_collection(None, &window, &root);
    assert!(clock.opening.get().is_none());
    assert!(clock.can_present());

    (window, root, ground)
}

fn wait_for_status(status: &gtk4::Box) {
    let (tx, rx) = futures_channel::oneshot::channel();
    let shown = Cell::new(Some(tx));
    let signal = status.connect_visible_notify(move |label| {
        if label.get_visible() {
            shown.take().unwrap().send(()).unwrap();
        }
    });
    glib::MainContext::default().block_on(async {
        let timeout = glib::timeout_future(Duration::from_secs(5));
        assert!(matches!(
            select(rx, timeout).await,
            Either::Left((Ok(()), _))
        ));
    });
    status.disconnect(signal);
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_device_opening_waits_for_a_frame_across_retry() {
    let (window, root, ground) = window();
    let clock = ground.imp();
    clock.start_collection(Some(Collection::Device), &window, &root);
    let wait = clock.opening.get().unwrap();
    assert!(!clock.can_present());
    assert!(!wait.status.get_visible());
    window.present();
    wait_for_status(&wait.status);
    let label = wait.status.first_child().and_downcast::<Label>().unwrap();
    assert_eq!(label.label(), "Opening collection…");
    assert!(!clock.can_present());

    let context = glib::MainContext::default();
    assert!(context.block_on(clock.retry_opening(async {
        assert!(!wait.status.get_visible());
        assert!(!clock.can_present());
        true
    })));
    assert!(!wait.status.get_visible());
    wait_for_status(&wait.status);
    assert!(!clock.can_present());
    assert!(wait.mount(&Screen::Fixed));
    assert!(!wait.status.get_visible());
    assert!(clock.can_present());
    assert!(wait.delay.take().is_none());

    assert!(wait.mount(&Screen::Waiting));
    assert!(!context.block_on(clock.retry_opening(async { false })));
    assert!(wait.delay.take().is_none());
    assert!(!clock.can_present());
    window.close();
}

#[cfg(feature = "account")]
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_account_wait_cannot_acknowledge_a_retired_screen() {
    let (window, root, ground) = window();
    let clock = ground.imp();
    clock.start_collection(Some(Collection::Account(Rc::default())), &window, &root);
    let wait = clock.opening.get().unwrap();
    assert!(!wait.status.get_visible());
    assert!(!clock.can_present());
    let first = std::sync::Arc::new(());
    let stale = Screen::Active(std::sync::Arc::downgrade(&first));
    assert!(wait.mount(&stale));
    assert!(clock.can_present());
    assert!(wait.delay.take().is_none());
    drop(first);
    assert!(!clock.can_present());

    assert!(wait.mount(&Screen::Waiting));
    window.present();
    wait_for_status(&wait.status);
    assert!(!wait.mount(&stale));
    assert!(wait.status.get_visible());
    assert_eq!(wait.status.accessible_role(), gtk4::AccessibleRole::Status);
    let text = wait.status.first_child().and_downcast::<Label>().unwrap();
    assert_eq!(text.accessible_role(), gtk4::AccessibleRole::Label);
    assert_eq!(text.label(), "Opening account…");
    assert!(!wait.status.is_focusable());
    assert!(!wait.status.can_target());
    assert!(!clock.can_present());

    let next = std::sync::Arc::new(());
    assert!(wait.mount(&Screen::Active(std::sync::Arc::downgrade(&next))));
    assert!(!wait.status.get_visible());
    assert!(clock.can_present());
    assert!(!wait.mount(&stale));
    assert!(clock.can_present());
    window.close();
}

/// GTK announces for a widget once it has the focus or a screen reader has asked for it.
const LATE: &str = r#"component App
  state saved = false
  action save
    saved = true
  view
    button (saved ? "Saved" : "Save") press=save aria-live="polite"
"#;

fn find(root: &Widget, wanted: &dyn Fn(&Widget) -> bool) -> Option<Widget> {
    if wanted(root) {
        return root.is_mapped().then(|| root.clone());
    }
    std::iter::successors(root.first_child(), WidgetExt::next_sibling)
        .find_map(|child| find(&child, wanted))
}

async fn shown(words: &str) -> Widget {
    let said = |w: &Widget| w.downcast_ref::<Label>().is_some_and(|l| l.text() == words);
    let limit = std::time::Instant::now() + Duration::from_secs(20);
    loop {
        let windows = Window::list_toplevels().into_iter();
        if let Some(found) = windows.filter_map(|w| find(&w, &said)).next() {
            return found;
        }
        assert!(std::time::Instant::now() < limit, "no {words}");
        glib::timeout_future(Duration::from_millis(20)).await;
    }
}

#[test]
#[ignore = "requires a GTK display"]
fn seeded_a_window_without_an_accessibility_bus_opens_late_and_announces() {
    // GTK reads the setting once in a process. `test` is what it falls back to without a bus.
    let Some(start) = std::env::var_os("EXACT_TEST_LAUNCH") else {
        let name = "a_window_without_an_accessibility_bus_opens_late_and_announces";
        for (backend, start) in [("test", "late"), ("test", "soon"), ("none", "late")] {
            let status = std::process::Command::new(std::env::current_exe().unwrap())
                .arg(format!("desktop::opening::tests::seeded_{name}"))
                .args(["--exact", "--ignored", "--nocapture"])
                .env("EXACT_TEST_LAUNCH", start)
                .env("GTK_A11Y", backend)
                .status()
                .unwrap();
            assert!(status.success(), "{backend} {start}: {status}");
        }
        return;
    };
    let late = start == "late";
    let (open, opened) = mpsc::channel();
    let done = Rc::new(Cell::new(false));
    let ended = done.clone();
    glib::MainContext::default().spawn_local(async move {
        if late {
            shown("Opening collection…").await;
        }
        open.send(()).unwrap();
        let save = shown("Save").await.ancestor(Button::static_type());
        let save = save.and_downcast::<Button>().unwrap();
        save.grab_focus();
        save.emit_clicked();
        let window = shown("Saved").await.root().and_downcast::<Window>();
        ended.set(true);
        window.unwrap().close();
    });
    let options = Options {
        collection: late.then_some(Collection::Device),
        ..Default::default()
    };
    let start = worker::work::<false, _, _>(
        contract::compile(LATE).unwrap(),
        false,
        HashMap::new(),
        move |_| {
            opened.recv().unwrap();
            Ok((api::Images::default(), (), ()))
        },
    );
    super::super::window("Late".into(), options, start).unwrap();
    assert!(done.get());
}
