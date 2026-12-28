use super::*;
use std::io::{BufRead, BufReader, Write};
use std::net::{TcpListener, TcpStream};
use std::sync::atomic::AtomicBool;
use std::time::Duration;

fn serve(
    app: &mut Installation,
    mut replies: Vec<Vec<u8>>,
    check: impl FnOnce(&Installation),
) -> Vec<String> {
    let listener = TcpListener::bind(("127.0.0.1", 0)).unwrap();
    let addr = listener.local_addr().unwrap();
    app.origin = format!("http://{addr}/release/update.json");
    replies.reverse();
    let server = thread::spawn(move || {
        let mut requests = Vec::new();
        for socket in listener.incoming() {
            let mut socket = socket.unwrap();
            socket
                .set_read_timeout(Some(Duration::from_secs(5)))
                .unwrap();
            let mut request = BufReader::new(&socket);
            let mut first = String::new();
            if request.read_line(&mut first).unwrap() == 0 {
                break;
            }
            requests.push(first.split_whitespace().nth(1).unwrap().to_string());
            for line in request.lines() {
                let line = line.unwrap().to_ascii_lowercase();
                if line.is_empty() {
                    break;
                }
                assert!(!line.starts_with("authorization:") && !line.starts_with("cookie:"));
            }
            if let Some(reply) = replies.pop() {
                let _ = socket.write_all(&reply);
            }
        }
        requests
    });
    check(app);
    drop(TcpStream::connect(addr).unwrap());
    server.join().unwrap()
}

fn ok(body: &[u8]) -> Vec<u8> {
    let mut reply = format!(
        "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: {}\r\n\r\n",
        body.len()
    )
    .into_bytes();
    reply.extend(body);
    reply
}

#[test]
fn seeded_network_gtk_discovers_verified_bytes_without_selecting_before_health() {
    let (f, mut app) = plain();
    let package = bytes("test.app", "Express", false);
    let meta = signed(&f, 1, &package);
    let expected = format!("/release/blobs/{}", encode_hex(blob(&package).sha256));
    let cancel = AtomicBool::new(false);
    let requests = serve(&mut app, vec![ok(&meta), ok(&package)], |app| {
        let pending = online::fetch(app, ActiveRelease::Embedded, &cancel, || Some(NOW)).unwrap();
        assert!(pending.is_some(), "a real signed update should be ready");
        assert_eq!(
            app.launch().unwrap().active_release(),
            ActiveRelease::Embedded
        );
    });
    assert_eq!(requests, ["/release/update.json", &expected]);
}

#[test]
fn seeded_network_gtk_reuses_verified_stage_after_close_and_rechecks_expiry() {
    let (f, mut app) = plain();
    let package = bytes("test.app", "Express", false);
    let meta = signed(&f, 1, &package);
    let fetch = |app: &Installation, active| {
        online::fetch(app, active, &AtomicBool::new(false), || Some(NOW)).unwrap()
    };
    let embedded = ActiveRelease::Embedded;
    serve(&mut app, vec![ok(&meta), ok(&package)], |app| {
        drop(fetch(app, embedded).unwrap());
    });
    let retry = serve(&mut app, vec![ok(&meta)], |app| {
        let p = fetch(app, embedded).unwrap();
        assert!(p.select(|| Some(NOW + 11)).is_err());
        assert_eq!(app.store().unwrap().select_launch().unwrap(), embedded);
    });
    assert_eq!(retry, ["/release/update.json"]);
}

#[test]
fn seeded_network_gtk_checks_trust_before_blobs_and_keeps_rotation_on_failure() {
    let (f, mut app) = plain();
    let package = bytes("test.app", "Express", false);
    let meta = signed(&f, 1, &package);
    let mut signed: SignedUpdateMetadata = serde_json::from_slice(&meta).unwrap();
    signed.targets.push(' ');
    let bad = serde_json::to_vec(&signed).unwrap();
    let active = ActiveRelease::Embedded;
    let check =
        |app: &Installation| online::fetch(app, active, &AtomicBool::new(false), || Some(NOW));
    for data in [
        ok(&bad),
        ok(&vec![b' '; METADATA_JSON_LIMIT + 1]),
        b"HTTP/1.1 302 Found\r\nLocation: /board/update.json\r\nContent-Length: 0\r\n\r\n".to_vec(),
        b"HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Length: 0\r\n\r\n".to_vec(),
    ] {
        let requests = serve(&mut app, vec![data], |app| assert!(check(app).is_err()));
        assert_eq!(requests, ["/release/update.json"]);
    }
    let mut root = f.root.clone();
    root.version += 1;
    let mut rotated: SignedUpdateMetadata = serde_json::from_slice(&meta).unwrap();
    rotated
        .root_chain
        .push(String::from_utf8(f.sign(&exact_trust::serialize_root(&root))).unwrap());
    let next = serde_json::to_vec(&rotated).unwrap();
    for body in [
        ok(&package[..package.len() - 1]),
        ok(&vec![0; package.len()]),
        ok(&vec![0; package.len() + 1]),
    ] {
        let req = serve(&mut app, vec![ok(&next), body], |app| {
            assert!(check(app).is_err());
        });
        assert_eq!(req.len(), 2);
        assert_eq!(app.store().unwrap().select_launch().unwrap(), active);
    }
    // A different document with the same version is not an accepted rotation.
    root.expires_at += 1;
    rotated.root_chain[0] = String::from_utf8(f.sign(&exact_trust::serialize_root(&root))).unwrap();
    let other = serde_json::to_vec(&rotated).unwrap();
    let req = serve(&mut app, vec![ok(&other)], |app| {
        assert!(check(app).is_err())
    });
    assert_eq!(req, ["/release/update.json"]);
    let req = serve(&mut app, vec![ok(&next), ok(&package)], |app| {
        check(app).unwrap().unwrap().select(|| Some(NOW)).unwrap();
    });
    assert_eq!(req.len(), 2);
    assert_eq!(app.launch().unwrap().open_asset(ASSET).unwrap(), package);
}

#[test]
fn seeded_network_gtk_skips_present_and_quarantined_packages() {
    let (f, mut app) = plain();
    let data = bytes("test.app", "Limited", false);
    let meta = signed(&f, 1, &data);
    let selected = select(&f, &app, 1, &data);
    let requests = serve(&mut app, vec![ok(&meta)], |app| {
        assert!(
            online::fetch(app, selected, &AtomicBool::new(false), || Some(NOW))
                .unwrap()
                .is_none()
        );
    });
    assert_eq!(requests, ["/release/update.json"]);
    finish(app.launch().unwrap(), false, false, false);
    finish(app.launch().unwrap(), false, false, false);
    let active = app.launch().unwrap().active_release();
    assert_eq!(active, ActiveRelease::Embedded);
    let requests = serve(&mut app, vec![ok(&meta)], |app| {
        assert!(online::fetch(app, active, &AtomicBool::new(false), || Some(NOW)).is_err());
    });
    assert_eq!(requests, ["/release/update.json"]);
    assert_eq!(app.store().unwrap().select_launch().unwrap(), active);
}

#[test]
fn seeded_network_gtk_checks_the_signed_package_before_selection() {
    let (f, mut app) = plain();
    let wrong = bytes("other.app", "Express", false);
    let meta = signed(&f, 1, &wrong);
    let active = ActiveRelease::Embedded;
    let cancel = AtomicBool::new(false);
    let req = serve(&mut app, vec![ok(&meta), ok(&wrong)], |app| {
        assert!(online::fetch(app, active, &cancel, || Some(NOW)).is_err());
    });
    assert_eq!(req.len(), 2);
    assert_eq!(app.store().unwrap().select_launch().unwrap(), active);
    let req = serve(&mut app, vec![], |app| {
        assert!(online::fetch(app, active, &AtomicBool::new(true), || Some(NOW)).is_err());
    });
    assert!(req.is_empty());
}

#[test]
fn seeded_network_gtk_says_why_it_refused_an_update_until_one_is_selected() {
    let (f, mut app) = plain();
    let active = ActiveRelease::Embedded;
    let package = bytes("test.app", "Express", false);
    let check = |app: &mut Installation, replies, cancelled| {
        serve(app, replies, |app| {
            let cancel = AtomicBool::new(cancelled);
            assert!(online::fetch(app, active, &cancel, || Some(NOW)).is_err());
        });
        refused::facts(&app.launch().unwrap())
    };
    let missing = || b"HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n".to_vec();
    let down = || b"HTTP/1.1 503 Busy\r\nContent-Length: 0\r\n\r\n".to_vec();
    let is = |reason: &str, sequence| (reason.to_owned(), sequence);
    // Nothing is published, or the window closed.
    assert_eq!(check(&mut app, vec![missing()], false), is("", 0));
    assert_eq!(check(&mut app, vec![], true), is("", 0));

    assert_eq!(check(&mut app, vec![down()], false), is("network", 0));
    let meta = signed(&f, 3, &package);
    let mut forged: SignedUpdateMetadata = serde_json::from_slice(&meta).unwrap();
    forged.targets.push(' ');
    let forged = serde_json::to_vec(&forged).unwrap();
    assert_eq!(
        check(&mut app, vec![ok(&forged)], false),
        is("signature", 0)
    );
    for (reply, reason) in [
        (missing(), "network"),
        (down(), "network"),
        (ok(&package)[..package.len()].to_vec(), "network"),
        (ok(&vec![0; package.len()]), "content"),
        (ok(&vec![0; package.len() + 1]), "content"),
    ] {
        let refused = check(&mut app, vec![ok(&meta), reply], false);
        assert_eq!(refused, is(reason, 3));
    }
    let other = bytes("other.app", "Express", false);
    let unfit = vec![ok(&signed(&f, 4, &other)), ok(&other)];
    assert_eq!(check(&mut app, unfit, false), is("incompatible", 4));
    let old = signed(&f, 2, &package);
    assert_eq!(check(&mut app, vec![ok(&old)], false), is("sequence", 2));

    // A folder is where the store writes a file, and then a file where it needs a folder.
    let lock = app.config.store_root.join("download.lock");
    fs::remove_file(&lock).unwrap();
    fs::create_dir(&lock).unwrap();
    assert_eq!(check(&mut app, vec![], false), is("storage", 0));
    fs::remove_dir(&lock).unwrap();
    let blobs = app.config.store_root.join("blobs");
    fs::rename(&blobs, blobs.with_extension("kept")).unwrap();
    fs::write(&blobs, "").unwrap();
    let full = vec![ok(&signed(&f, 5, &package)), ok(&package)];
    assert_eq!(check(&mut app, full, false), is("storage", 5));
    fs::remove_file(&blobs).unwrap();
    fs::rename(blobs.with_extension("kept"), &blobs).unwrap();
    let old = signed(&f, 2, &package);
    assert_eq!(check(&mut app, vec![ok(&old)], false), is("sequence", 2));

    let next = signed(&f, 6, &package);
    serve(&mut app, vec![ok(&next), ok(&package)], |app| {
        let pending = online::fetch(app, active, &AtomicBool::new(false), || Some(NOW));
        let pending = pending.unwrap().unwrap();
        assert_eq!(refused::facts(&app.launch().unwrap()), is("sequence", 2));
        pending.select(|| Some(NOW)).unwrap();
    });
    // A launch that ends here would count against the release, so this reads the store.
    let kept = || {
        app.store()
            .unwrap()
            .refused()
            .unwrap()
            .map(|r| (r.reason, r.sequence))
    };
    assert_eq!(kept(), None);
    let install = |sequence| {
        let meta = signed(&f, sequence, &package);
        app.install_at(&meta, &package, || Some(NOW)).is_ok()
    };
    assert!(!install(2));
    assert_eq!(kept(), Some((Sequence, 2)));
    // Release 6 is selected already.
    assert!(install(6));
    assert_eq!(kept(), Some((Sequence, 2)));
    assert!(install(7));
    assert_eq!(kept(), None);
    for _ in 0..2 {
        let session = app.launch().unwrap();
        assert_eq!(refused::facts(&session), is("", 0));
        finish(session, false, false, false);
    }
    assert_eq!(refused::facts(&app.launch().unwrap()), is("boot", 7));
}
