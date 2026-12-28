//! The files that `assets` in `app.json` lists for the app's modules.
use contract::Manifest;
use std::fs;

#[test]
fn a_listed_file_or_folder_is_there_on_every_host() {
    let dir = std::env::temp_dir().join(format!("contract-listed-{}", std::process::id()));
    let _ = fs::remove_dir_all(&dir);
    fs::create_dir_all(dir.join("assets/words/nl")).unwrap();
    for file in [
        "one.json",
        "words/en.wav",
        "words/nl/een.wav",
        "words/.note",
    ] {
        fs::write(dir.join("assets").join(file), "data").unwrap();
    }
    fs::write(dir.join("note.txt"), "outside").unwrap();
    let list = |assets: &str| {
        let json = format!(r#"{{"app":{{"id":"test.listed","name":"Listed"}},"assets":{assets}}}"#);
        fs::write(dir.join("app.json"), json).unwrap();
        let manifest = Manifest::read(&dir)?;
        let listed = manifest.assets(&dir, "ios");
        for host in ["web", "ios", "macos", "android", "linux", "windows"] {
            assert_eq!(manifest.check_files(&dir, host).err(), listed.clone().err());
        }
        listed.map(Vec::from_iter)
    };
    assert_eq!(
        list(r#"["assets/words", "assets/one.json", "assets/words/en.wav"]"#).unwrap(),
        [
            "assets/one.json",
            "assets/words/en.wav",
            "assets/words/nl/een.wav"
        ]
    );
    assert_eq!(list(r#"["assets"]"#).unwrap().len(), 3);
    let missing = list(r#"["assets/words/fr.wav"]"#).unwrap_err();
    for part in ["app.json", "`assets`", "assets/words/fr.wav"] {
        assert!(missing.contains(part), "{missing}");
    }
    for outside in [
        "note.txt",
        "/assets/one.json",
        "assets/../note.txt",
        "assets//one.json",
    ] {
        let why = list(&format!("[{outside:?}]")).unwrap_err();
        assert!(!why.contains("cannot be read"), "{why}");
    }
    #[cfg(unix)]
    {
        std::os::unix::fs::symlink(dir.join("note.txt"), dir.join("assets/words/link")).unwrap();
        let why = list(r#"["assets/words"]"#).unwrap_err();
        assert!(why.contains("link"), "{why}");
    }
    fs::remove_dir_all(dir).unwrap();
}

#[test]
fn a_file_listed_under_one_host_is_in_that_app_alone() {
    let dir = std::env::temp_dir().join(format!("contract-listed-hosts-{}", std::process::id()));
    let _ = fs::remove_dir_all(&dir);
    let (app, bundle) = (dir.join("app"), dir.join("bundle"));
    let files = ["assets/tape/1.mp3", "assets/one.png", "assets/both.mp3"];
    let manifest = r#"{"app":{"id":"test.hosts","name":"Hosts"},"assets":["assets/both.mp3"],
        "host":{"web":{"assets":["assets/tape","assets/both.mp3"]},"android":{"assets":["assets/one.png"]}}}"#;
    let source = "component App:\n  view:\n    image \"assets/one.png\" alt=\"One\"\n";
    fs::create_dir_all(app.join("assets/tape")).unwrap();
    fs::write(app.join("app.json"), manifest).unwrap();
    let plan = contract::compile(source).unwrap();
    let manifest = Manifest::read(&app).unwrap();
    let missing = |host: &str| manifest.check_files(&app, host).unwrap_err();
    for host in ["ios", "web"] {
        assert!(missing(host).contains("both.mp3"), "{}", missing(host));
    }
    // Only the app for Android needs this file, so the others build without it.
    fs::write(app.join("assets/both.mp3"), "data").unwrap();
    for host in ["ios", "macos", "web", "linux", "windows"] {
        manifest.check_files(&app, host).unwrap();
    }
    assert!(
        missing("android").contains("one.png"),
        "{}",
        missing("android")
    );
    let refused = manifest.check_assets(&app, "ios", &plan).unwrap_err();
    assert!(refused.contains("`host.ios.assets`"), "{refused}");
    // So is a file in a folder that is missing here.
    fs::remove_dir(app.join("assets/tape")).unwrap();
    let inside = contract::compile(&source.replace("one.png", "tape/1.png")).unwrap();
    let refused = manifest.check_assets(&app, "ios", &inside).unwrap_err();
    assert!(refused.contains("assets/tape/1.png"), "{refused}");
    fs::create_dir(app.join("assets/tape")).unwrap();
    for file in files {
        fs::write(app.join(file), "data").unwrap();
    }
    let web = Vec::from_iter(manifest.assets(&app, "web").unwrap());
    assert_eq!(web, ["assets/both.mp3", "assets/tape/1.mp3"]);
    let holds = |host: &str, prefix: &str| {
        for file in files {
            let copy = bundle.join(format!("{prefix}{file}"));
            fs::create_dir_all(copy.parent().unwrap()).unwrap();
            fs::copy(app.join(file), copy).unwrap();
        }
        let page = Default::default();
        manifest.omit_assets(&app, host, &bundle, &page).unwrap();
        files.map(|file| bundle.join(format!("{prefix}{file}")).exists())
    };
    assert_eq!(holds("ios", ""), [false, false, true]);
    assert_eq!(holds("android", "app_"), [false, true, true]);
    // The page names a file that the iOS app leaves out. The web publishes what a page names.
    let refused = manifest.check_assets(&app, "ios", &plan).unwrap_err();
    let built = manifest.omit_assets(&app, "ios", &bundle, &plan);
    assert_eq!(built.unwrap_err(), refused);
    for part in ["assets/one.png", "`host.ios.assets`"] {
        assert!(refused.contains(part), "{refused}");
    }
    manifest.check_assets(&app, "android", &plan).unwrap();
    manifest.check_assets(&app, "web", &plan).unwrap();
    fs::remove_dir_all(dir).unwrap();
}
