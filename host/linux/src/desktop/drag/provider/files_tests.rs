use super::*;
use gtk4::glib;

#[test]
fn seeded_rich_declines_an_entire_invalid_collection() {
    let store = super::super::tests::catalogue();
    let pair = "assets%2Fa.png\nassets%2Fb%20%26%20c.png\n";
    for name in [
        "",
        "%2Ehidden",
        "..%2Fout",
        "a%5Cb",
        "n%0A",
        "bad%00",
        "bad%3A",
        "%",
        "  ",
    ] {
        assert!(
            Collection::read(pair, &format!("Valid\n{name}\n"), &store).is_err(),
            "{name}"
        );
    }
    assert!(Collection::read("assets%2Fa.png\nassets%2Fgone.png\n", "A\nB\n", &store).is_err());
    assert!(Collection::read(pair, "Only\n", &store).is_err());
    assert!(Collection::read(pair, "A\nB", &store).is_err());
    assert!(Collection::read("", "", &store).is_err());
    assert!(filename("a.png", &"e".repeat(252)).is_none());
    assert_eq!(filename("a.jpeg", "山.JPG").as_deref(), Some("山.JPG"));
}

#[test]
fn seeded_rich_stages_once_and_keeps_active_files_during_reclamation() {
    let root = tempfile::tempdir().unwrap();
    let cache = root.path().join("cache");
    let store = super::super::tests::catalogue();
    let album = Collection::read(
        "assets%2Fa.png\nassets%2Fb%20%26%20c.png\n",
        "Trip\nTrip\n",
        &store,
    )
    .unwrap();
    assert!(!cache.exists());
    let paths = std::thread::scope(|scope| {
        let second = scope.spawn(|| album.paths_in(&cache).unwrap());
        let first = album.paths_in(&cache).unwrap();
        assert_eq!(first, second.join().unwrap());
        first
    });
    assert_ne!(paths[0], paths[1]);
    assert_eq!(paths[0].file_name(), paths[1].file_name());
    assert_eq!(
        fs::read(&paths[0]).unwrap(),
        &*store.photos.get("assets/a.png").unwrap()
    );
    let dir = paths[0].parent().unwrap().parent().unwrap();
    File::open(dir)
        .unwrap()
        .set_modified(std::time::UNIX_EPOCH)
        .unwrap();
    assert!(room(&cache, CACHE_BYTES).is_err());
    assert!(dir.is_dir());
    drop(album);
    assert!(paths[1].is_file());
    assert!(room(&cache, CACHE_BYTES).is_ok());
    assert!(!dir.exists());
    let invalid = Collection {
        items: vec![
            Item {
                name: "ok.png".into(),
                content: Content::Bytes(Arc::from(&b"A"[..])),
            },
            Item {
                name: "missing/path".into(),
                content: Content::Bytes(Arc::from(&b"B"[..])),
            },
        ],
        total: 2,
        published: OnceLock::new(),
    };
    assert!(invalid.paths_in(&cache).is_err());
    assert_eq!(fs::read_dir(&cache).unwrap().count(), 0);
}

#[cfg(feature = "script-http")]
#[test]
fn seeded_rich_carries_app_files_as_they_were_when_the_drag_began() {
    let root = tempfile::tempdir().unwrap();
    let (folder, cache) = (root.path().join("app"), root.path().join("cache"));
    fs::create_dir_all(folder.join("mail")).unwrap();
    fs::write(folder.join("mail/a81f.pdf"), "report").unwrap();
    fs::write(folder.join("private"), "private").unwrap();
    fs::write(root.path().join("outside"), "outside").unwrap();
    std::os::unix::fs::symlink(root.path().join("outside"), folder.join("mail/link")).unwrap();
    let store = Store {
        app: Some((folder.clone(), "fs.read app:/data/mail".into())),
        ..super::super::tests::catalogue()
    };
    let read = |paths: &[&str], names: &str| {
        // As Contract encodes each path.
        let encode = |path: &&str| glib::Uri::escape_string(path, None, false).to_string() + "\n";
        let paths = paths.iter().map(encode);
        Collection::read(&paths.collect::<String>(), names, &store)
    };
    for path in [
        "app:/data/mail/gone",
        "app:/data/mail/link",
        "app:/data/mail/../private",
        "app:/data/mail",
        "app:/data/private",
        "app:/tmp/a",
    ] {
        let refused = read(&["app:/data/mail/a81f.pdf", path], "A\nB\n").err();
        assert!(refused.unwrap().starts_with(path), "{path}");
    }
    let report = "app:/data/mail/a81f.pdf";
    assert!(read(&[report; 21], &"A\n".repeat(21)).is_err());
    let files = read(&[report, "assets/a.png"], "Report.pdf\nTrip\n").unwrap();
    // The app replaces the file, and then removes it, before the receiver asks for it.
    fs::write(folder.join("next"), "newer report").unwrap();
    fs::rename(folder.join("next"), folder.join("mail/a81f.pdf")).unwrap();
    fs::remove_file(folder.join("mail/a81f.pdf")).unwrap();
    let paths = files.paths_in(&cache).unwrap();
    let names = paths.iter().map(|p| p.file_name().unwrap());
    assert_eq!(names.collect::<Vec<_>>(), ["Report.pdf", "Trip.png"]);
    assert_eq!(fs::read(&paths[0]).unwrap(), b"report");
    fs::write(&paths[0], "edited").unwrap();

    let long = folder.join("mail/long");
    File::create(&long)
        .unwrap()
        .set_len(DRAG_BYTES + 1)
        .unwrap();
    assert!(read(&["app:/data/mail/long"], "A\n").is_err());
    File::options()
        .write(true)
        .open(&long)
        .unwrap()
        .set_len(9)
        .unwrap();
    let cut = read(&["app:/data/mail/long"], "A\n").unwrap();
    File::options()
        .write(true)
        .open(&long)
        .unwrap()
        .set_len(3)
        .unwrap();
    assert!(cut.paths_in(&cache).unwrap_err().contains("shorter"));
}
