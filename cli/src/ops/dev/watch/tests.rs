use super::*;
use crate::ops::dev::server::DevServer;

#[test]
fn seeded_macos_dev_watch_tracks_only_reachable_package_inputs() {
    let root = tempfile::tempdir().unwrap();
    let app = root.path().join("apps/notes");
    let modules = root.path().join("node_modules");
    let package = modules.join("@shared/notes");
    fs::create_dir_all(&app).unwrap();
    fs::create_dir_all(&package).unwrap();
    fs::write(app.join("app.ts"), "export { answer } from './helper';").unwrap();
    let helper = app.join("helper.ts");
    fs::write(&helper, "export { answer } from '@shared/notes';").unwrap();
    let manifest = package.join("package.json");
    fs::write(&manifest, r#"{"main":"index.ts"}"#).unwrap();
    let entry = package.join("index.ts");
    fs::write(&entry, "export { answer } from './value';").unwrap();
    let value = package.join("value.ts");
    fs::write(&value, "export const answer = 1;").unwrap();
    let mut inputs = InputWatch::new(&app);
    inputs.watch_typescript();
    fs::write(package.join("unused.ts"), "unreachable").unwrap();
    fs::create_dir_all(modules.join("unrelated")).unwrap();
    fs::create_dir_all(app.join("node_modules/@shared/unrelated")).unwrap();
    inputs.rebuild(false, |_| panic!("unrelated dependency triggered a reload"));

    let mut builds = 0;
    fs::write(&value, "export const answer = 100;").unwrap();
    inputs.rebuild(false, |_| builds += 1);
    assert_eq!(builds, 1);
    fs::write(&manifest, r#"{"main":"next.ts"}"#).unwrap();
    inputs.rebuild(false, |_| builds += 1);
    assert_eq!(builds, 2);
    fs::write(&value, "retired").unwrap();
    inputs.rebuild(false, |_| panic!("retired transitive dependency"));
    let next = package.join("next.ts");
    fs::write(&next, "export const answer = 2;").unwrap();
    inputs.rebuild(false, |_| {
        builds += 1;
        if builds == 3 {
            fs::write(&next, "export const answer = 30;").unwrap();
        }
    });
    assert_eq!(builds, 4);
    fs::remove_file(&next).unwrap();
    inputs.rebuild(false, |_| builds += 1);
    assert_eq!(builds, 5);
    let local = app.join("node_modules/@shared/notes");
    fs::create_dir_all(&local).unwrap();
    fs::write(local.join("index.ts"), "export const answer = 6;").unwrap();
    inputs.rebuild(false, |_| builds += 1);
    assert_eq!(builds, 6);
    fs::write(&next, "export const answer = 60;").unwrap();
    inputs.rebuild(false, |_| panic!("shadowed hoisted dependency"));
    fs::remove_dir_all(&local).unwrap();
    inputs.rebuild(false, |_| builds += 1);
    assert_eq!(builds, 7);
    fs::write(&helper, "export const answer = 4;").unwrap();
    inputs.rebuild(false, |_| builds += 1);
    fs::write(&next, "export const answer = 500;").unwrap();
    inputs.rebuild(false, |_| panic!("dependency is no longer imported"));
}
#[test]
fn discovered_imports_follow_edits_refusals_and_removed_edges() {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().canonicalize().unwrap();
    fs::write(
        app.join("app.json"),
        r#"{"name":"Watcher","lang":"en","app":{"id":"org.example.watch","name":"Watcher"}}"#,
    )
    .unwrap();
    let entry = app.join("app.contract");
    let first = app.join(".parts/first.contract");
    let next = app.join(".parts/next.contract");
    fs::create_dir(first.parent().unwrap()).unwrap();
    let use_card = |file: &str| {
        format!("use {{ Card }} from \"./.parts/{file}.contract\"\ncomponent App:\n  view:\n    Card()\n")
    };
    let card = |text: &str| format!("component Card:\n  view:\n    text \"{text}\"\n");
    fs::write(&entry, use_card("first")).unwrap();
    #[cfg(target_os = "macos")]
    {
        let mut paths = Vec::new();
        let native = exact_macos::build::build_dev_generation_observing(
            &app,
            temp.path(),
            Some(1),
            Some(&mut paths),
        );
        assert!(
            native.is_err() && paths.contains(&first),
            "the native refusal must report the missing import"
        );
    }
    let mut inputs = InputWatch::new(&app);
    let mut server = DevServer::bind(app.clone(), Some(0), false).unwrap();
    let publish = |watch: &mut InputWatch, server: &mut DevServer| {
        let outcome = server.rebuild();
        // As if every input changed after the build began.
        watch.captured = SystemTime::UNIX_EPOCH;
        watch.observe(SourceTarget::Web, outcome.source_paths, outcome.passed);
        outcome.passed
    };
    let mut results = Vec::new();
    inputs.rebuild(true, |watch| results.push(publish(watch, &mut server)));
    assert_eq!(
        results,
        [false, false],
        "reconcile the newly discovered missing import once"
    );
    inputs.rebuild(false, |_| panic!("unchanged refusal rebuilt"));

    fs::write(&first, card("First")).unwrap();
    results.clear();
    inputs.rebuild(false, |watch| results.push(publish(watch, &mut server)));
    assert_eq!(
        results,
        [true],
        "creating the missing import repairs the preview"
    );
    let staged = first.with_file_name("replacement");
    fs::write(&staged, card("Other")).unwrap();
    crate::ops::dev::dev_tests::replace_preserving_time(&staged, &first);
    results.clear();
    inputs.rebuild(false, |watch| results.push(publish(watch, &mut server)));
    assert_eq!(
        results,
        [true],
        "a replacement can keep the size and write time"
    );
    let (_, _, html) = crate::ops::dev::dev_tests::http_get(server.port(), "/");
    assert!(html.contains("Other"));

    fs::remove_file(&first).unwrap();
    results.clear();
    inputs.rebuild(false, |watch| results.push(publish(watch, &mut server)));
    assert_eq!(results, [false]);

    fs::write(&next, card("Discovered")).unwrap();
    fs::write(&entry, use_card("next")).unwrap();
    results.clear();
    inputs.rebuild(false, |watch| {
        results.push(publish(watch, &mut server));
        if results.len() == 1 {
            fs::write(&next, card("Saved during discovery")).unwrap();
        }
    });
    assert_eq!(
        results,
        [true, true],
        "reconcile a save before the new import was watched"
    );
    let (status, _, html) = crate::ops::dev::dev_tests::http_get(server.port(), "/");
    assert_eq!(status, 200);
    assert!(html.contains("Saved during discovery"));

    fs::write(&first, card("Retired")).unwrap();
    inputs.rebuild(false, |_| panic!("removed dependency rebuilt"));
    fs::write(&entry, "component App:\n  view:\n    text \"Standalone\"\n").unwrap();
    results.clear();
    inputs.rebuild(false, |watch| results.push(publish(watch, &mut server)));
    assert_eq!(
        results,
        [true],
        "retiring the final imported edge needs no follow-up"
    );
    fs::remove_file(&next).unwrap();
    inputs.rebuild(false, |_| panic!("retired import removal rebuilt"));
}
#[test]
fn unavailable_inputs_remain_watched_until_each_target_retires_them() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let hidden = root.join(".shared.contract");
    let mut inputs = InputWatch::new(&root);
    inputs.observe(SourceTarget::Web, vec![hidden.clone()], false);
    inputs.observe(SourceTarget::Macos, vec![hidden.clone()], true);
    inputs.rebuild(false, |_| {});
    inputs.observe(SourceTarget::Web, Vec::new(), false);
    inputs.observe(SourceTarget::Macos, Vec::new(), true);
    fs::write(&hidden, "repaired").unwrap();
    let mut builds = 0;
    inputs.rebuild(false, |_| builds += 1);
    assert_eq!(builds, 1);
    inputs.observe(SourceTarget::Web, Vec::new(), true);
    fs::remove_file(hidden).unwrap();
    inputs.rebuild(false, |_| panic!("both targets retired this path"));
}

#[cfg(unix)]
#[test]
fn a_new_input_that_changed_during_the_build_needs_another() {
    use std::os::unix::fs::symlink;
    type Change = fn(&Path);
    let cases: [(&str, usize, Change); 7] = [
        ("nothing", 1, |_| {}),
        ("a file outside the package", 1, |root| {
            fs::write(root.join("notes.txt"), "").unwrap()
        }),
        ("a saved file", 2, |root| {
            fs::write(root.join("packages/card/card.contract"), "two").unwrap()
        }),
        ("an older file in its place", 2, |root| {
            fs::rename(
                root.join("packages/older"),
                root.join("packages/card/card.contract"),
            )
            .unwrap()
        }),
        ("a new file", 2, |root| {
            fs::write(root.join("packages/card/card.forma"), "").unwrap()
        }),
        ("a removed file", 2, |root| {
            fs::remove_file(root.join("packages/card/card.contract")).unwrap()
        }),
        ("a link to another folder", 2, |root| {
            symlink("../packages/other", root.join("node_modules/next")).unwrap();
            fs::rename(
                root.join("node_modules/next"),
                root.join("node_modules/card"),
            )
            .unwrap()
        }),
    ];
    for (name, expected, change) in cases {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().canonicalize().unwrap();
        for folder in ["app", "node_modules", "packages/card", "packages/other"] {
            fs::create_dir_all(root.join(folder)).unwrap();
        }
        for file in ["older", "card/card.contract", "other/card.contract"] {
            fs::write(root.join("packages").join(file), "one").unwrap();
        }
        symlink("../packages/card", root.join("node_modules/card")).unwrap();
        // The build begins once the clock of the file system has moved on.
        let start = SystemTime::now();
        let clock = root.join("app/.clock");
        while fs::write(&clock, "").is_err() || changed(&clock.metadata().unwrap()) <= Some(start) {
        }
        let card = root.join("node_modules/card");
        let paths = ["card.contract", "card.forma"].map(|file| card.join(file));
        let mut watch = InputWatch::new(&root.join("app"));
        let mut builds = 0;
        watch.rebuild(true, |watch| {
            builds += 1;
            if builds == 1 {
                change(&root);
                watch.captured = start + TIME_STEP;
            }
            watch.observe(SourceTarget::Web, paths.to_vec(), true);
        });
        assert_eq!(builds, expected, "{name}");
        fs::write(card.join("card.forma"), "later").unwrap();
        watch.rebuild(false, |_| builds += 1);
        assert_eq!(builds, expected + 1, "{name}, then a new file");
    }
}
