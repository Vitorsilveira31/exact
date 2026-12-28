//! `close()` in an action closes the window it ran in, and an app's only window stays.
use super::*;

const NOTES: &str = r#"routes nav:
  notes "/"
  note "/note/:id"
component App:
  state leaving = false
  task leave when leaving:
    after(2000, done)
  action another:
    openWindow(path("note", "2"))
  action next:
    openWindow(path("note", "3"))
    close()
  action done:
    close()
  action later:
    leaving = true
  view:
    main navigationKey=`${top(nav).id}` width="100%" height="100%":
      for e in stack(nav) key=e.id:
        let name = e.name == "notes" ? "Notes" : `Note ${e.params.id}`
        column navigationKey=`${e.id}` position="absolute" inset=0 padding-top=120 gap=20:
          text(name)
          button `Close ${name}` press=done
          button `Close ${name} later` press=later
          button "Open another" press=another
          button "Open the next one" press=next
"#;

#[test]
#[ignore = "opens and closes windows on an iPad Simulator the test creates"]
fn an_action_closes_its_window_on_an_ipad() {
    let app = tempfile::tempdir().unwrap();
    std::fs::write(app.path().join("app.contract"), NOTES).unwrap();
    std::fs::write(
        app.path().join("app.json"),
        r#"{"app":{"name":"Closing","id":"org.example.closing"}}"#,
    )
    .unwrap();
    let source = app.path().join("app.contract");
    let app = build::build_app_from(OPTIONS, "window-close", &source).unwrap();
    let device = simulator::Simulator::pad("window-close").unwrap();
    device.install(&app).unwrap();
    let seen = Driver::build().drive(
        &device,
        &app.identifier,
        &[
            "launch",
            "wait Notes",
            "tap Close Notes",
            "see alone",
            "tap Open another",
            "wait Note 2",
            "see two",
            "tap Close Note 2",
            "away",
            "activate",
            "wait Notes",
            "gone Note 2",
            "tap Open another",
            "wait Note 2",
            "tap Close Note 2 later",
            "away",
            "activate",
            "wait Notes",
            "gone Note 2",
            "tap Open the next one",
            "wait Note 3",
            "gone Notes",
            "see next",
        ],
    );
    let shows = |name: &str, label: &str| seen[name].last().unwrap().iter().any(|l| l == label);
    assert!(shows("alone", "Notes"), "{seen:?}");
    assert!(shows("next", "Note 3"), "{seen:?}");
}
