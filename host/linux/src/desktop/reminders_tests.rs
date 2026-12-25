use super::*;

#[test]
fn seeded_rejected_ticket_does_not_end_activation() {
    let (send, requests) = unbounded();
    let mut receiver = Receiver {
        directory: PathBuf::new(),
        requests,
        app: None,
        signal: None,
    };
    send.unbounded_send(Request::Open("invalid".into(), None))
        .unwrap();
    send.unbounded_send(Request::Present).unwrap();
    drop(send);
    glib::MainContext::new().block_on(async {
        assert_eq!(receiver.next().await, Some(None));
        assert_eq!(receiver.next().await, None);
    });
}

#[test]
fn seeded_dbus_activation_opens_the_note_or_the_start_page() {
    use std::{collections::BTreeMap, fs};
    if !crate::providers::portal_tests::private_session() {
        return;
    }
    let root = glib::user_data_dir();
    let applications = root.join("applications");
    fs::create_dir_all(&applications).unwrap();
    let link = root.join("notes");
    std::os::unix::fs::symlink(std::env::current_exe().unwrap(), &link).unwrap();
    let plan = contract::compile(
        r#"routes nav:
  home "/":
    note "/notes/:id"
component App:
  view:
    column:
      if top(nav).name == "note":
        text top(nav).params.id testId="page"
      else:
        text "Home" testId="page"
"#,
    )
    .unwrap();
    let cases = [
        ("notes", "/notes/42", "42"),
        ("upgrade", "/removed", "Home"),
    ];
    for (name, _, _) in cases {
        fs::write(
            applications.join(format!("org.example.{name}.desktop")),
            format!(
                "[Desktop Entry]\nType=Application\nName=Notes\nExec={}\nDBusActivatable=true\n",
                link.display()
            ),
        )
        .unwrap();
    }
    for (name, path, expected) in cases {
        let mut app = api::describe(&root, &plan, false).unwrap();
        app.id = format!("org.example.{name}");
        let token = glib::uuid_string_random().to_string();
        let tickets = notifications::tickets(&data_dir(&app).unwrap());
        fs::create_dir_all(&tickets).unwrap();
        if name == "notes" {
            seed(&tickets, 129, 60);
            seed(&tickets, 1, 8 * 86400);
        }
        let ticket = tickets.join(&token);
        fs::write(&ticket, serde_json::to_vec(&("one", path)).unwrap()).unwrap();
        let id = app.id.clone();
        glib::idle_add_local_once(move || {
            let args = (
                "open-reminder",
                vec![token.to_variant()],
                BTreeMap::<String, glib::Variant>::new(),
            );
            let bus = gio::bus_get_sync(gio::BusType::Session, gio::Cancellable::NONE).unwrap();
            bus.call(
                Some(&id),
                &format!("/org/example/{name}"),
                "org.freedesktop.Application",
                "ActivateAction",
                Some(&args.to_variant()),
                None,
                gio::DBusCallFlags::NONE,
                5000,
                gio::Cancellable::NONE,
                |result| {
                    result.unwrap();
                },
            );
        });
        let mut entry = LaunchUrl::default();
        let _receiver = Receiver::register(&app, &plan, &mut entry, true)
            .unwrap()
            .unwrap();
        assert!(!ticket.exists());
        if name == "notes" {
            let limit = std::time::Instant::now() + std::time::Duration::from_secs(10);
            while fs::read_dir(&tickets).unwrap().count() != 128 {
                assert!(std::time::Instant::now() < limit, "launch kept old tickets");
                std::thread::sleep(std::time::Duration::from_millis(50));
            }
        }
        let mut host: crate::Host =
            crate::Host::boot(plan.clone(), entry.url(), (), (), (540, 480)).unwrap();
        host.frame().unwrap();
        assert_eq!(host.text("page").as_deref(), Some(expected));
    }
}

fn seed(folder: &std::path::Path, count: usize, age: u64) {
    let posted = std::time::SystemTime::now() - std::time::Duration::from_secs(age);
    for _ in 0..count {
        std::fs::File::create(folder.join(glib::uuid_string_random().as_str()))
            .unwrap()
            .set_modified(posted)
            .unwrap();
    }
}

#[test]
fn seeded_portable_launch_keeps_the_installed_copys_recent_tickets() {
    if !crate::providers::portal_tests::private_session() {
        return;
    }
    let (_, requests) = unbounded();
    let receiver = Receiver {
        directory: glib::user_data_dir().join("org.example.shared"),
        requests,
        app: None,
        signal: None,
    };
    let folder = notifications::tickets(&receiver.directory);
    std::fs::create_dir_all(&folder).unwrap();
    seed(&folder, 129, 60);
    seed(&folder, 1, 8 * 86400);
    glib::MainContext::new().block_on(receiver.sweep()).unwrap();
    assert_eq!(std::fs::read_dir(&folder).unwrap().count(), 129);
}
