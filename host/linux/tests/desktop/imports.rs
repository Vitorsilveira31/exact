use super::*;

fn reserve(group: &Arc<Budget>) -> Reservation {
    Reservation {
        group: group.clone(),
        window: Usage::default(),
        used: Usage::default(),
    }
}

/// The copy of a file that the person picked.
pub(in crate::desktop) fn picked(name: &str, bytes: &[u8]) -> Preview {
    let folder = tempfile::tempdir().unwrap();
    let path = folder.path().join(name);
    std::fs::write(&path, bytes).unwrap();
    let cancel = gio::Cancellable::new();
    let mut batch = copy(vec![path], reserve(&Arc::default()), &cancel).unwrap();
    batch.entries.remove(0).1
}

#[test]
fn seeded_file_import_pins_private_copies_and_releases_the_last_preview() {
    let folder = tempfile::tempdir().unwrap();
    let image = folder.path().join("été\nmarin.png");
    let other = folder.path().join("note.txt");
    let png = include_bytes!("../../../../apps/apple-images/assets/sample.png");
    std::fs::write(&image, png).unwrap();
    std::fs::write(&other, b"hello").unwrap();
    let group = Arc::default();
    let cancel = gio::Cancellable::new();
    let batch = copy(vec![other, image.clone()], reserve(&group), &cancel).unwrap();
    let again = copy(vec![image.clone()], reserve(&group), &cancel).unwrap();
    std::fs::remove_file(image).unwrap();
    let fields: Vec<_> = batch.wire.split('\0').collect();
    assert_eq!(fields.len(), 8);
    assert_eq!(&fields[1..4], ["note.txt", "text/plain", "5"]);
    assert_eq!(fields[5], "été\nmarin.png");
    assert_eq!(fields[6], "image/png");
    assert_eq!(fields[7], png.len().to_string());
    assert!(!batch.wire.contains(folder.path().to_str().unwrap()));
    assert!(fields[0].starts_with("app:/tmp/picked/"));
    assert_eq!(fields[0], batch.entries[0].0);
    assert_eq!(fields[4], batch.entries[1].0);
    assert_ne!(fields[0], again.entries[0].0);
    assert_ne!(fields[4], again.entries[0].0);
    drop(again);
    assert!(api::raster(&batch.entries[0].1.read().unwrap()).is_err());
    let preview = batch.entries[1].1.clone();
    drop(batch);
    assert_eq!(group.storage.lock().unwrap().bytes, png.len() + 5);
    assert!(api::raster(&preview.read().unwrap()).is_ok());
    drop(preview);
    assert_eq!(group.storage.lock().unwrap().files, 0);
    assert_eq!(group.storage.lock().unwrap().bytes, 0);
}

#[test]
fn seeded_file_import_refuses_partial_special_cancelled_and_oversized_batches() {
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("one");
    let link = dir.path().join("two");
    std::fs::write(&path, b"12").unwrap();
    std::os::unix::fs::symlink(&path, &link).unwrap();
    let group = Arc::default();
    let cancel = gio::Cancellable::new();
    for invalid in [
        link,
        dir.path().to_owned(),
        dir.path().join("missing"),
        "/dev/null".into(),
    ] {
        assert!(copy(vec![path.clone(), invalid], reserve(&group), &cancel).is_err());
        assert_eq!(group.storage.lock().unwrap().bytes, 0);
        assert_eq!(group.storage.lock().unwrap().files, 0);
    }
    assert!(copy(vec![path.clone(); MAX_BATCH + 1], reserve(&group), &cancel).is_err());
    let mut last = reserve(&group);
    last.window.bytes = MAX_BYTES - 1;
    assert_eq!(copy(vec![path.clone()], last, &cancel).err(), Some(FULL));
    let mut full = reserve(&group);
    full.window.files = MAX_FILES;
    assert_eq!(copy(vec![path.clone()], full, &cancel).err(), Some(FULL));
    let readers = [(); 4].map(|_| Reader::start(&group, &cancel).unwrap());
    assert!(Reader::start(&group, &cancel).is_none());
    drop(readers);
    assert!(Reader::start(&group, &cancel).is_some());
    let mut windows = [reserve(&group), reserve(&group)];
    for w in &mut windows {
        w.charge(MAX_FILES, MAX_BYTES).unwrap();
    }
    assert!(copy(vec![path.clone()], reserve(&group), &cancel).is_err());
    drop(windows);
    cancel.cancel();
    assert!(copy(vec![path.clone()], reserve(&group), &cancel).is_err());
    assert!(copy(vec![path], reserve(&group), &gio::Cancellable::new()).is_ok());
}

#[test]
fn seeded_file_import_requires_the_original_live_session_even_after_copying() {
    let plan = contract::compile(
        r#"component Attach:
  state count = 0
  action picked(items: Picked[]):
    count = count + 1
  view:
    column:
      input type="file" change=picked testId="attach" aria-label="Attachment"
      text `Count ${count}`
"#,
    )
    .unwrap();
    let mut host: crate::Host = crate::Host::boot(plan, "/", (), (), (300, 300)).unwrap();
    host.frame().unwrap();
    let node = host.find("attach").unwrap();
    let field = Arc::new(host.engine.picker(node).unwrap());
    let (tx, rx) = mpsc::channel();
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("image.png");
    std::fs::write(
        &path,
        include_bytes!("../../../../apps/apple-images/assets/sample.png"),
    )
    .unwrap();
    let mut store = Store::default();
    for attempt in ["cancel", "reset", "commit", "replace"] {
        let (reply, mut result) = futures_channel::oneshot::channel();
        let cancel = gio::Cancellable::new();
        let request = Request {
            target: Target {
                visit: 0,
                node,
                generation: 0,
            },
            field: field.clone(),
            step: Step::Read(Ok(vec![path.clone()])),
            cancel: cancel.clone(),
            reply,
        };
        assert!(!store.handle(request, &tx, None, &mut host).unwrap());
        let Action::Files(done) = rx.recv_timeout(std::time::Duration::from_secs(5)).unwrap()
        else {
            panic!("missing selection")
        };
        match attempt {
            "reset" => {
                store.revoke(&host);
                assert!(cancel.is_cancelled());
                assert!(store.reading.upgrade().is_some());
            }
            "cancel" => cancel.cancel(),
            _ => {}
        }
        let committed = store.handle(*done, &tx, None, &mut host).unwrap();
        if matches!(attempt, "reset" | "cancel") {
            assert!(!committed && store.previews.is_empty());
            assert!(result.try_recv().is_err());
        } else {
            assert!(committed);
            assert_eq!(
                result.try_recv().unwrap().unwrap(),
                Ok(Some("image.png".into()))
            );
            host.frame().unwrap();
        }
    }
    assert_eq!(store.previews.len(), 2);
    for (key, preview) in &store.previews {
        assert!(!store.previews.contains_key(&format!("{key}/..")));
        assert!(api::raster(&preview.read().unwrap()).is_ok());
    }
    let decoding = store.previews.values().next().unwrap().clone();
    store.revoke(&host);
    assert!(store.previews.is_empty());
    let budget = store.private.as_ref().unwrap();
    assert_eq!(budget.storage.lock().unwrap().files, 1);
    drop(decoding);
    assert_eq!(budget.storage.lock().unwrap().files, 0);
}

const RETRY: &str = r#"component Attach:
  state draft = "none"
  state problem = ""
  state failures = 0
  action loaded(files: Picked[]):
    draft = files.map(f => f.name).join(",")
    problem = ""
  action failedImport(message: string):
    failures = failures + 1
    problem = message
  view:
    column:
      input type="file" multiple change=loaded error=failedImport testId="attach" aria-label="Import"
      text testId="log" `${draft}|${problem}|${failures}`
"#;

/// Hands `chosen` to the store as the dialog does, and returns its answer with whether the app
/// heard one. `between` runs while the copy waits to be taken.
fn import(
    store: &mut Store,
    host: &mut crate::Host,
    chosen: Result<Vec<PathBuf>>,
    between: impl FnOnce(&gio::Cancellable),
) -> (bool, Option<Result<Option<String>>>) {
    import_step(store, host, Step::Read(chosen), between)
}

fn import_step(
    store: &mut Store,
    host: &mut crate::Host,
    step: Step,
    between: impl FnOnce(&gio::Cancellable),
) -> (bool, Option<Result<Option<String>>>) {
    let node = host.find("attach").unwrap();
    let (tx, rx) = mpsc::channel();
    let (reply, mut answer) = futures_channel::oneshot::channel();
    let cancel = gio::Cancellable::new();
    let copies = !matches!(step, Step::Read(Err(_)));
    let request = Request {
        target: Target {
            visit: 0,
            node,
            generation: 0,
        },
        field: Arc::new(host.engine.picker(node).unwrap()),
        cancel: cancel.clone(),
        step,
        reply,
    };
    let mut heard = store.handle(request, &tx, None, host).unwrap();
    if copies {
        let limit = std::time::Duration::from_secs(5);
        let Action::Files(done) = rx.recv_timeout(limit).unwrap() else {
            panic!("missing selection")
        };
        between(&cancel);
        heard = store.handle(*done, &tx, None, host).unwrap();
    }
    host.frame().unwrap();
    (heard, answer.try_recv().ok().flatten())
}

#[test]
fn seeded_a_failed_import_sends_one_error_and_keeps_the_draft() {
    let boot = |source: &str| -> crate::Host {
        let plan = contract::compile(source).unwrap();
        let links = api::desktop_links();
        let mut host = crate::Host::boot_product(plan, "/", (), (), (300, 300), links).unwrap();
        host.frame().unwrap();
        host
    };
    let dir = tempfile::tempdir().unwrap();
    let [one, two] = ["one.txt", "two.txt"].map(|name| dir.path().join(name));
    std::fs::write(&one, "1").unwrap();
    let both = || Ok(vec![one.clone(), two.clone()]);
    let idle = |_: &gio::Cancellable| {};
    let caption = |text: &str| (true, Some(Ok(Some(text.to_owned()))));
    let told = (true, Some(Ok(None)));

    let mut host = boot(RETRY);
    let mut store = Store::default();
    let log = |host: &crate::Host| host.text("log").unwrap();
    let first = import(&mut store, &mut host, Ok(vec![one.clone()]), idle);
    assert_eq!(first, caption("one.txt"));
    assert_eq!(log(&host), "one.txt||0");

    // The first file is copied before the second is found missing.
    assert_eq!(import(&mut store, &mut host, both(), idle), told);
    assert_eq!(log(&host), "one.txt|copy-failed|1");
    assert_eq!(store.previews.len(), 1);
    let budget = store.private.clone().unwrap();
    assert_eq!(budget.storage.lock().unwrap().files, 1);

    // The dialog's own refusal, such as a file without a local path.
    let refused = import(&mut store, &mut host, Err(UNREADABLE), idle);
    assert_eq!(refused, told);
    assert_eq!(log(&host), "one.txt|copy-failed|2");

    // The field left while the copy ran.
    let late = import(&mut store, &mut host, both(), |cancel| cancel.cancel());
    assert_eq!(late, (false, None));
    assert_eq!(log(&host), "one.txt|copy-failed|2");

    std::fs::write(&two, "22").unwrap();
    let retry = import(&mut store, &mut host, both(), idle);
    assert_eq!(retry, caption("2 files selected"));
    assert_eq!(log(&host), "one.txt,two.txt||2");

    // Without a handler the window says why.
    let mut host = boot(&RETRY.replace(" error=failedImport", ""));
    std::fs::remove_file(&two).unwrap();
    let silent = import(&mut Store::default(), &mut host, both(), idle);
    assert_eq!(silent, (false, Some(Err(UNREADABLE))));
    assert_eq!(log(&host), "none||0");
}

/// 30 files, three of them pictures, in a folder and in one inside it.
pub(in crate::desktop) fn album(root: &Path) -> PathBuf {
    let album = root.join("photos");
    std::fs::create_dir_all(album.join("2026/empty")).unwrap();
    for i in 0..27 {
        let place = ["", "2026/"][i % 2];
        std::fs::write(album.join(format!("{place}note-{i:02}.txt")), "note").unwrap();
    }
    for picture in ["z.JPG", "2026/a.jpg", "2026/b.png"] {
        std::fs::write(album.join(picture), "12").unwrap();
    }
    album
}

#[test]
fn seeded_a_folder_hands_every_file_that_the_input_takes_with_its_path() {
    let source = RETRY
        .replace("type=\"file\" multiple", "type=\"file\" webkitdirectory=true accept=kinds")
        .replace(
            "  state failures",
            "  state kinds = \"\"\n  action pictures:\n    kinds = \"image/*, nonsense\"\n  state failures",
        )
        .replace("f => f.name", "f => f.name + \"=\" + f.relativePath")
        .replace("      text testId", "      button \"Pictures\" press=pictures testId=\"pictures\"\n      text testId");
    let plan = contract::compile(&source).unwrap();
    let links = api::desktop_links();
    let mut host: crate::Host =
        crate::Host::boot_product(plan, "/", (), (), (300, 300), links).unwrap();
    host.frame().unwrap();
    let node = host.find("attach").unwrap();
    let dir = tempfile::tempdir().unwrap();
    let root = album(dir.path());
    std::os::unix::fs::symlink("/etc", root.join("link")).unwrap();
    let mut store = Store::default();
    let mut choose = |host: &mut crate::Host, root: &Path| {
        let options = host.engine.file_input(node).unwrap();
        assert!(options.folder);
        let step = Step::Folder(root.to_owned(), options.accept);
        let (heard, answer) = import_step(&mut store, host, step, |_| {});
        let log = host.text("log").unwrap();
        let (files, rest) = log.split_once('|').unwrap();
        let files: Vec<_> = files.split(',').map(str::to_owned).collect();
        (heard, answer, files, rest.to_owned())
    };

    let (heard, answer, files, rest) = choose(&mut host, &root);
    assert!(heard && rest == "|0");
    assert_eq!(answer, Some(Ok(Some("photos".into()))));
    assert_eq!(files.len(), 30);
    assert_eq!(files[0], "a.jpg=photos/2026/a.jpg");
    let paths: Vec<_> = files.iter().map(|f| f.split_once('=').unwrap().1).collect();
    assert!(paths.is_sorted(), "{paths:?}");
    assert_eq!(
        paths
            .iter()
            .filter(|p| p.starts_with("photos/2026/"))
            .count(),
        15
    );

    // The next folder is read with the list of that moment.
    host.press(host.find("pictures").unwrap()).unwrap();
    host.frame().unwrap();
    let pictures = [
        "a.jpg=photos/2026/a.jpg",
        "b.png=photos/2026/b.png",
        "z.JPG=photos/z.JPG",
    ];
    assert_eq!(choose(&mut host, &root).2, pictures);
    // Neither a name that is not text, nor a folder or a file that nobody may read, stops the import.
    use std::os::unix::{ffi::OsStrExt as _, fs::PermissionsExt as _};
    std::fs::write(root.join(std::ffi::OsStr::from_bytes(b"\xff.txt")), "").unwrap();
    let locked = root.join("lost+found");
    std::fs::create_dir(&locked).unwrap();
    std::fs::set_permissions(&locked, std::fs::Permissions::from_mode(0)).unwrap();
    let unread = root.join("2026/aa.jpg");
    std::fs::write(&unread, "").unwrap();
    std::fs::set_permissions(&unread, std::fs::Permissions::from_mode(0)).unwrap();
    let (heard, _, files, _) = choose(&mut host, &root);
    std::fs::set_permissions(&locked, std::fs::Permissions::from_mode(0o700)).unwrap();
    assert!(heard);
    assert_eq!(files, pictures);

    // `/` has no name that the paths could begin with.
    let (heard, answer, _, rest) = choose(&mut host, Path::new("/"));
    assert!(heard && answer == Some(Ok(None)));
    assert_eq!(rest, "copy-failed|1");

    // A folder without a picture is a choice too.
    assert_eq!(choose(&mut host, &root.join("2026/empty")).2, [""]);

    std::fs::create_dir(dir.path().join("many")).unwrap();
    for i in 0..=MAX_FILES {
        std::fs::File::create(dir.path().join(format!("many/{i}.png"))).unwrap();
    }
    let (heard, answer, files, rest) = choose(&mut host, &dir.path().join("many"));
    assert!(heard && answer == Some(Ok(None)));
    assert_eq!(
        (files, rest.as_str()),
        (vec![String::new()], "too-many-files|2")
    );
}

/// The process that runs the test above writes to a log of its own.
#[test]
fn a_folder_import_names_in_the_log_what_it_leaves_out() {
    let test = "seeded_a_folder_hands_every_file_that_the_input_takes_with_its_path";
    let module = module_path!().split_once("::").unwrap().1;
    let run = std::process::Command::new(std::env::current_exe().unwrap())
        .args([&format!("{module}::{test}"), "--exact", "--nocapture"])
        .output()
        .unwrap();
    let log = String::from_utf8_lossy(&run.stderr);
    assert!(run.status.success(), "{log}");
    for line in [
        "A file input ignores `nonsense` in `accept`.",
        "A file input leaves out the folder `photos/lost+found`: ",
        "A file input leaves out `photos/2026/aa.jpg`, which cannot be read.",
        "A file input leaves out \"\\xFF.txt\" in `photos`: its name is not UTF-8.",
    ] {
        assert!(log.contains(line), "{line}\n{log}");
    }
}

#[test]
fn seeded_a_stopped_import_sends_one_cancel_unless_the_app_has_the_files() {
    let source = RETRY
        .replace("error=failedImport", "error=failedImport cancel=stopped")
        .replace(
            "  view:",
            "  action stopped:\n    problem = problem + \"stopped\"\n  view:",
        );
    let plan = contract::compile(&source).unwrap();
    let links = api::desktop_links();
    let mut host = crate::Host::boot_product(plan, "/", (), (), (300, 300), links).unwrap();
    host.frame().unwrap();
    let node = host.find("attach").unwrap();
    let field = Arc::new(host.engine.picker(node).unwrap());
    let dir = tempfile::tempdir().unwrap();
    let [one, two] = ["one.txt", "two.txt"].map(|name| dir.path().join(name));
    std::fs::write(&one, "1").unwrap();
    std::fs::write(&two, "2").unwrap();
    let (tx, rx) = mpsc::channel();
    let mut store = Store::default();
    let mut handle = |host: &mut crate::Host, cancel: &gio::Cancellable, step| {
        let (reply, answer) = futures_channel::oneshot::channel();
        let request = Request {
            target: Target {
                visit: 0,
                node,
                generation: 0,
            },
            field: field.clone(),
            cancel: cancel.clone(),
            step,
            reply,
        };
        let changed = store.handle(request, &tx, None, host).unwrap();
        host.frame().unwrap();
        (changed, answer)
    };
    let copied = || {
        let limit = std::time::Duration::from_secs(5);
        let Action::Files(done) = rx.recv_timeout(limit).unwrap() else {
            panic!("missing selection")
        };
        done.step
    };
    let log = |host: &crate::Host| host.text("log").unwrap();

    // Stopped after the app got the files.
    let first = gio::Cancellable::new();
    handle(&mut host, &first, Step::Read(Ok(vec![one])));
    let done = copied();
    assert!(handle(&mut host, &first, done).0);
    let (changed, mut answer) = handle(&mut host, &first, Step::Stopped);
    assert!(!changed && answer.try_recv().is_err());
    assert_eq!(log(&host), "one.txt||0");

    // Stopped twice while the finished copy waits.
    let second = gio::Cancellable::new();
    handle(&mut host, &second, Step::Read(Ok(vec![two])));
    let done = copied();
    let (changed, mut answer) = handle(&mut host, &second, Step::Stopped);
    assert!(changed);
    assert_eq!(answer.try_recv(), Ok(Some(Ok(None))));
    assert!(!handle(&mut host, &second, Step::Stopped).0);
    assert!(!handle(&mut host, &second, done).0);
    assert_eq!(log(&host), "one.txt|stopped|0");
}

#[test]
fn seeded_an_import_that_must_wait_reaches_no_error_action() {
    let plan = contract::compile(RETRY).unwrap();
    let links = api::desktop_links();
    let mut host = crate::Host::boot_product(plan, "/", (), (), (300, 300), links).unwrap();
    host.frame().unwrap();
    let node = host.find("attach").unwrap();
    let file = tempfile::NamedTempFile::new().unwrap();
    let mut choose = |store: &mut Store| {
        let (reply, mut answer) = futures_channel::oneshot::channel();
        let request = Request {
            target: Target {
                visit: 0,
                node,
                generation: 0,
            },
            field: Arc::new(host.engine.picker(node).unwrap()),
            cancel: gio::Cancellable::new(),
            step: Step::Read(Ok(vec![file.path().into()])),
            reply,
        };
        let (tx, _) = mpsc::channel();
        assert!(!store.handle(request, &tx, None, &mut host).unwrap());
        host.frame().unwrap();
        assert_eq!(host.text("log").unwrap(), "none||0");
        answer.try_recv().unwrap().unwrap().unwrap_err()
    };

    let mut store = Store::default();
    let group = store.private.get_or_insert_default().clone();
    let readers: Vec<_> =
        std::iter::from_fn(|| Reader::start(&group, &gio::Cancellable::new())).collect();
    let other = choose(&mut store);
    assert_eq!(other, "Wait for an import to finish in another window.");
    store.reading = Arc::downgrade(&readers[0]);
    let previous = choose(&mut store);
    assert_eq!(previous, "Wait for the previous import to finish.");
}

/// The action that receives a picked file sends a part of it through app.ts (LLP 1185.002 D4).
/// Only that window can send it, until it gives up the file. Each can send what is in the app's
/// folder.
#[cfg(feature = "script-http")]
#[test]
fn seeded_the_change_action_sends_a_part_of_the_picked_file() {
    use crate::app_files::AppFiles;
    use std::io::{BufRead, BufReader};
    let server = std::net::TcpListener::bind("127.0.0.1:0").unwrap();
    let origin = format!("http://{}", server.local_addr().unwrap());
    let source = format!(
        r#"import {{ fetch }} from "exact:http";
function put(path) {{
    return "" + fetch("{origin}/part", {{ method: "PUT", exactBodyFrom: {{ path, start: 3, end: 8 }} }}).status;
}}
export {{ put }};"#
    );
    let range = source.rfind("export {").unwrap()..source.len();
    let names = [("put".to_owned(), "put".to_owned())];
    let input = exact_js_ibex_compile::BundleInput::admit(&source, range.clone(), &names);
    let input = input.unwrap().with_http();
    let module = exact_js_ibex_compile::compile_bundle("app.bundle.mjs", &input, Some(range));
    let grants = [format!("net.fetch {origin}"), "fs.read app:/tmp".into()];
    let module = module.unwrap().with_fetch_grants(&grants).bytes;
    let plan = contract::compile(
        r#"component Attach:
  mutation answer as shape string
  action picked(items: Picked[]):
    send answer = put(match items.at(1) { case some(f) => f.path, case none => "" })
  view:
    column:
      input type="file" change=picked testId="attach" aria-label="Attachment"
      text testId="answer" match answer { case some(t) => t, case none => "none" }
"#,
    )
    .unwrap();
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("own"), b"own").unwrap();
    let open = script::opener::<Arc<AppFiles>>(Ok(dir.path().into()), module);
    let [calls, other] = [(); 2].map(|()| open(&plan).unwrap());
    for window in [&calls, &other] {
        assert_eq!(window.files.open("app:/data/own").unwrap().1, 0..3);
    }
    let files = calls.files.clone();
    let mut host = crate::Host::<_, ()>::boot(plan, "/", calls, (), (300, 300)).unwrap();
    let (tx, woken) = mpsc::channel();
    host.wake_with(Box::new(move || {
        let _ = tx.send(());
    }));
    host.frame().unwrap();
    let node = host.find("attach").unwrap();
    // A second file shares the window's copy with it.
    let paths = ["other", "file"].map(|name| dir.path().join(name));
    std::fs::write(&paths[0], b"another").unwrap();
    std::fs::write(&paths[1], b"0123456789").unwrap();
    let (tx, rx) = mpsc::channel();
    let mut store = Store::default();
    let (reply, _result) = futures_channel::oneshot::channel();
    let request = Request {
        target: Target {
            visit: 0,
            node,
            generation: 0,
        },
        field: Arc::new(host.engine.picker(node).unwrap()),
        step: Step::Read(Ok(paths.to_vec())),
        cancel: gio::Cancellable::new(),
        reply,
    };
    assert!(!store.handle(request, &tx, None, &mut host).unwrap());
    let limit = std::time::Duration::from_secs(20);
    let Action::Files(done) = rx.recv_timeout(limit).unwrap() else {
        panic!("missing selection")
    };
    assert!(store.handle(*done, &tx, None, &mut host).unwrap());
    let (tx, sockets) = mpsc::channel();
    std::thread::spawn(move || tx.send(server.accept().unwrap().0));
    let socket = sockets.recv_timeout(limit).unwrap();
    socket.set_read_timeout(Some(limit)).unwrap();
    let mut socket = BufReader::new(socket);
    let mut head = String::new();
    while !head.ends_with("\r\n\r\n") {
        assert!(socket.read_line(&mut head).unwrap() > 0, "{head}");
    }
    let mut body = [0; 5];
    socket.read_exact(&mut body).unwrap();
    assert_eq!(&body, b"34567", "{head}");
    let reply = b"HTTP/1.1 201 Created\r\nContent-Length: 0\r\n\r\n";
    socket.get_mut().write_all(reply).unwrap();
    while host.text("answer").as_deref() != Some("201") {
        woken.recv_timeout(limit).unwrap();
        host.settle().unwrap();
        host.frame().unwrap();
    }

    // A picture that is still being decoded holds the copy.
    let decoding = store.previews.clone();
    for name in decoding.keys() {
        assert!(files.open(name).is_ok());
        assert!(other.files.open(name).is_err());
    }
    store.revoke(&host);
    for name in decoding.keys() {
        assert!(files.open(name).is_err());
    }
}

pub(in crate::desktop) fn cancel_on_another_thread(request: Request) {
    let cancel = request.cancel.clone();
    thread::spawn(move || cancel.cancel()).join().unwrap();
}

#[cfg(feature = "origin")]
pub(in crate::desktop) fn dismiss(input: &Sender<Action>, control: &Control) {
    let job = Request {
        target: control.target,
        field: control.picker.clone().unwrap(),
        cancel: gio::Cancellable::new(),
        step: Step::Dismissed,
        reply: futures_channel::oneshot::channel().0,
    };
    input.send(Action::Files(Box::new(job))).unwrap();
}

#[cfg(feature = "origin")]
pub(in crate::desktop) fn pick(
    input: &Sender<Action>,
    control: &Control,
    paths: Vec<PathBuf>,
    mut pages: Option<&mut origin::tests::Pages>,
) -> Result<Option<String>> {
    let (reply, mut answer) = futures_channel::oneshot::channel();
    let job = Request {
        target: control.target,
        field: control.picker.clone().unwrap(),
        cancel: gio::Cancellable::new(),
        step: Step::Read(Ok(paths)),
        reply,
    };
    input.send(Action::Files(Box::new(job))).unwrap();
    let answered = crate::desktop::wait_tests::wait(async {
        let Some(frames) = pages.as_mut() else {
            return answer.await;
        };
        loop {
            match select(answer, frames.next()).await {
                Either::Left((ready, _)) => return ready,
                Either::Right((frame, pending)) => {
                    let frame = frame.unwrap().unwrap();
                    input.send(Action::Presented(frame.receipt.id)).unwrap();
                    answer = pending;
                }
            }
        }
    });
    let answer = answered.expect("collection worker did not answer the file request");
    answer.unwrap_or(Err("retired"))
}
