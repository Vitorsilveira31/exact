//! A Swift writer saves a package from an Exact window (LLP 1115.002).
use super::*;
use std::os::unix::fs::MetadataExt;

/// Run one set of steps from `modules/check` and return the text and the identity of the audio
/// in the package `name`.
fn run(executable: &Path, home: &Path, steps: &str, name: &str) -> (String, u64) {
    let lesson = home.join(name);
    let mut cmd = Command::new(executable);
    cmd.env("CFFIXED_USER_HOME", home)
        .env("LESSON_CHECK", steps)
        .env("LESSON_NEXT", home.join("Next.lesson"));
    if lesson.exists() {
        cmd.env("LESSON", &lesson);
    }
    let status = run_probe_command(executable, &mut cmd);
    assert!(status.success(), "{steps}: {status}");
    (
        fs::read_to_string(lesson.join("text.txt")).unwrap(),
        fs::metadata(lesson.join("media/audio.m4a")).unwrap().ino(),
    )
}

#[test]
#[ignore = "opens three AppKit document windows"]
fn seeded_package_commands_do_not_change_the_original() {
    let source = workspace_root().join("host/macos/tests/document");
    let out = workspace_root().join("target/macos-document/commands");
    let home = tempfile::tempdir().unwrap();
    let app = home.path().join("app");
    copy_dir(&source, &app);
    let path = app.join("app.json");
    let mut config: serde_json::Value = serde_json::from_slice(&fs::read(&path).unwrap()).unwrap();
    let document = &mut config["host"]["macos"]["document"];
    *document =
        serde_json::json!([document,{"name":"Book","type":"test.lesson.book","extension":"book"}]);
    fs::write(path, config.to_string()).unwrap();
    let executable = build_app(&app, &release_in(out)).unwrap().executable;
    assert_eq!(
        run(&executable, home.path(), "commands", "One.lesson").0,
        "A"
    );
    assert_eq!(
        fs::read_to_string(home.path().join("Two.book/title.txt")).unwrap(),
        "Book"
    );
}

#[test]
#[ignore = "opens AppKit windows, types in them and saves packages"]
fn seeded_swift_document_keeps_every_edit() {
    let source = workspace_root().join("host/macos/tests/document");
    for worker in [false, true] {
        let name = if worker { "worker" } else { "main" };
        let out = workspace_root().join("target/macos-document").join(name);
        let temp = tempfile::tempdir().unwrap();
        let app = temp.path().join("app");
        copy_dir(&source, &app);
        if worker {
            let file = app.join("app.contract");
            let text = fs::read_to_string(&file).unwrap()
                + "      list virtualized=true width=\"20rem\" height=\"10rem\":\n        for i in range(80) key=i:\n          row height=40:\n            text `Row ${i}`\n";
            fs::write(file, text).unwrap();
        }
        let executable = build_app(&app, &release_in(out)).unwrap().executable;
        let home = temp.path().join("home");
        fs::create_dir(&home).unwrap();
        let (mut before, audio) = run(&executable, &home, "save", "One.lesson");
        assert_eq!(before, "ABCDEFGHI", "{name}");
        let one = home.join("One.lesson");
        copy_dir(&one, &home.join("Next.lesson"));
        fs::write(home.join("Next.lesson/text.txt"), "Next").unwrap();
        // Close and Quit follow a keystroke that Swift has not seen yet.
        for (steps, key) in [("close", "X"), ("quit", "Y")] {
            let (text, same) = run(&executable, &home, steps, "One.lesson");
            assert!(
                text.len() == before.len() + 1 && text.contains(key),
                "{name} {steps}: {text}"
            );
            assert_eq!(same, audio, "{name} {steps} rewrote the audio");
            before = text;
        }
        // Save and Save As join the app's own File command although the app was not active.
        run(&executable, &home, "away", "One.lesson");
        // The window stays open for the second lesson, and the edit goes there.
        run(&executable, &home, "replace", "One.lesson");
        let next = fs::read_to_string(home.join("Next.lesson/text.txt")).unwrap();
        assert!(next.len() == 5 && next.contains('X'), "{name}: {next}");
        // An untitled lesson that is not saved leaves no file.
        let mut untitled = Command::new(&executable);
        untitled
            .env("CFFIXED_USER_HOME", &home)
            .env("LESSON_CHECK", "untitled");
        assert!(run_probe_command(&executable, &mut untitled).success());
        assert_eq!(fs::read_to_string(one.join("text.txt")).unwrap(), before);

        let links = home.join("Links.lesson");
        copy_dir(&one, &links);
        for (link, target) in [
            ("in.txt", links.join("text.txt")),
            ("out.txt", one.join("text.txt")),
            ("out", one.clone()),
        ] {
            std::os::unix::fs::symlink(target, links.join(link)).unwrap();
        }
        run(&executable, &home, "keep", "Links.lesson");
        let kept = links.join("in.txt");
        assert!(fs::symlink_metadata(&kept).unwrap().is_file());
        assert_eq!(fs::read_to_string(kept).unwrap(), before);
    }
}

#[test]
#[ignore = "opens AppKit windows, stops the app before the first save and launches it again"]
fn seeded_draft_comes_back_until_it_is_saved_or_discarded() {
    let source = workspace_root().join("host/macos/tests/document");
    let out = workspace_root().join("target/macos-document/main");
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().join("app");
    copy_dir(&source, &app);
    let executable = build_app(&app, &release_in(out)).unwrap().executable;
    let home = temp.path().join("home");
    fs::create_dir(&home).unwrap();
    let launch = |steps: &str, more: &[(&str, &str)]| {
        let mut cmd = Command::new(&executable);
        cmd.args(["-NSQuitAlwaysKeepsWindows", "YES"])
            .env("CFFIXED_USER_HOME", &home)
            .env("LESSON_CHECK", steps)
            .envs(more.iter().copied());
        let status = run_probe_command(&executable, &mut cmd);
        assert!(status.success(), "{steps} {more:?}: {status}");
    };
    let drafts = || -> Vec<_> {
        let folder = home.join("Library/Autosave Information");
        let folders = [folder.join("test.lesson drafts"), folder];
        let entries = folders.iter().flat_map(fs::read_dir).flatten();
        entries
            .map(|entry| entry.unwrap().path())
            .filter(|path| path.extension().is_some_and(|e| e == "lesson"))
            .collect()
    };
    let saved = |file: &str| fs::read_to_string(home.join("One.lesson").join(file)).unwrap();

    launch("draft", &[("LESSON_TEXT", "D")]);
    // Only the draft has this recording.
    fs::write(drafts()[0].join("media/audio.m4a"), "voice").unwrap();
    launch("recover", &[]);
    let text = saved("text.txt");
    assert!(text.len() == 2 && text.contains('D'), "{text}");
    assert_eq!(saved("media/audio.m4a"), "voice");
    launch("new", &[]);

    launch("draft", &[("LESSON_TEXT", "D")]);
    launch("recover", &[("LESSON_THEN", "discard")]);
    launch("new", &[]);
    assert!(drafts().is_empty());

    // Where macOS keeps the windows of an app that quits, it keeps the draft and does not ask.
    launch("quit", &[]);
    launch("recover", &[]);
    assert!(saved("text.txt").contains('Y'));

    // The module cannot read this one. It stays after the app quits.
    launch("draft", &[("LESSON_TEXT", "?")]);
    launch("new", &[("LESSON_REFUSED", "")]);
    let [draft] = &drafts()[..] else {
        panic!("{:?}", drafts())
    };
    fs::write(draft.join("text.txt"), "E").unwrap();

    // The draft edited last comes back first.
    let old = draft.with_file_name("old.lesson");
    copy_dir(draft, &old);
    fs::write(old.join("text.txt"), "O").unwrap();
    let time = fs::metadata(draft).unwrap().modified().unwrap() - Duration::from_secs(60);
    fs::File::open(&old).unwrap().set_modified(time).unwrap();
    for text in ['E', 'O'] {
        launch("recover", &[]);
        assert!(saved("text.txt").contains(text));
    }
    launch("new", &[]);
}

#[test]
#[ignore = "builds a small app with a document in development and release, with and without a field"]
fn seeded_document_app_builds_with_and_without_a_field() {
    let source = workspace_root().join("host/macos/tests/document");
    let out = workspace_root().join("target/macos-document");
    let mut failed = Vec::new();
    for release in [false, true] {
        for field in [false, true] {
            let temp = tempfile::tempdir().unwrap();
            let app = temp.path().join("app");
            copy_dir(&source, &app);
            // The launch part of the check would stop a development build from reusing its host.
            fs::remove_dir_all(app.join("modules/check")).unwrap();
            for (file, line, keep) in [
                ("app.json", "\"launch\"", false),
                ("app.contract", "      textarea", field),
            ] {
                let text = fs::read_to_string(app.join(file)).unwrap();
                assert!(text.contains(line));
                let lines = text
                    .lines()
                    .filter(|l| keep || !l.trim_start().starts_with(line.trim()));
                fs::write(app.join(file), lines.collect::<Vec<_>>().join("\n") + "\n").unwrap();
            }
            let options = MacosBuildOptions {
                release,
                ..release_in(out.join(format!("{release}-{field}")))
            };
            if let Err(error) = build_app(&app, &options) {
                failed.push(format!("release={release} field={field}: {error:?}"));
            }
        }
    }
    assert!(failed.is_empty(), "{}", failed.join("\n"));
}

pub(super) fn copy_dir(from: &Path, to: &Path) {
    fs::create_dir_all(to).unwrap();
    for entry in fs::read_dir(from).unwrap() {
        let path = entry.unwrap().path();
        let to = to.join(path.file_name().unwrap());
        if path.is_dir() {
            copy_dir(&path, &to);
        } else {
            fs::copy(&path, to).unwrap();
        }
    }
}
