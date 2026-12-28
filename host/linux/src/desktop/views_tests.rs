use super::*;

#[test]
fn seeded_old_widget_cannot_answer_after_remount() {
    let (tx, rx) = std::sync::mpsc::channel();
    let target = Target {
        node: 5,
        visit: 1,
        generation: 3,
    };
    let retired = Arc::default();
    let old = Events::new(
        tx.clone(),
        target,
        Arc::clone(&retired),
        "owned".into(),
        #[cfg(feature = "camera")]
        Default::default(),
    );
    for _ in 0..33 {
        old.emit("entered", Some("old".into()));
    }
    let queued = rx.try_iter().collect::<Vec<_>>();
    assert_eq!(queued.len(), 32);
    old.route.lease.revoke();
    old.emit("entered", None);
    assert!(rx.try_recv().is_err());
    let new = Events::new(
        tx,
        target,
        retired.clone(),
        "owned".into(),
        #[cfg(feature = "camera")]
        Default::default(),
    );
    #[cfg(feature = "camera")]
    {
        let source = Arc::new(AtomicBool::new(true));
        let old_feed = new.clone().source(source.clone());
        old_feed.emit("scanned", Some("stale".into()));
        source.store(false, Ordering::Release);
        let Action::Child(_, stale) = rx.try_recv().unwrap() else {
            panic!()
        };
        assert!(!stale.active());
        assert!(new.active());
    }
    new.emit("entered", Some("new".into()));
    let Action::Child(_, current) = rx.try_recv().unwrap() else {
        panic!()
    };
    assert_eq!(current.value, r#"{"args":["new"],"exact:event":"entered"}"#);
    assert!(current.active());
    for action in queued {
        assert!(matches!(action, Action::Child(_, message) if !message.active()));
    }
    retired.store(true, Ordering::Release);
    assert!(!current.active());
}

/// Commands wait for the window to be in front, also when a module presents nothing.
#[cfg(exact_native)]
#[test]
fn seeded_an_app_with_only_view_commands_follows_its_window() {
    use crate::providers::Package;
    use exact_module_schema::local;
    let root = tempfile::tempdir().unwrap();
    let write = |name: &str, text: &str| {
        let path = root.path().join(name);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, text).unwrap();
    };
    write("modules/ink/linux/lib.rs", "");
    write(
        "modules/ink/module.contract",
        "module:\n  view ink-canvas:\n    command clear() once\n",
    );
    write(
        "app.json",
        r#"{"app":{"id":"test.ink","name":"Ink"},"packages":["local/ink"]}"#,
    );
    write(
        "app.contract",
        r#"use ink-canvas from "local/ink"
component App:
  action clear:
    ink-canvas.clear(target="a")
  view:
    column:
      ink-canvas id="a" height=60
      button "Clear" press=clear
"#,
    );
    let plan = contract::compile_path(&root.path().join("app.contract")).unwrap();
    let target = exact_module_schema::Target::Linux;
    let schema = local::load(root.path(), "local/ink", target).unwrap();
    let package = Package::linked(&serde_json::to_vec(&schema).unwrap(), || {
        panic!("view commands do not call a service")
    });
    let grants = Default::default();
    let mut calls = Services::start(&plan, vec![package.unwrap()], grants, None, target).unwrap();
    let inbox = super::super::editor::Inbox::connect(&mut calls, &[], &Registry::default());
    assert!(inbox.unwrap().is_some());
}
