use super::*;

#[test]
fn style_edits_keep_the_text_of_every_file_they_change() {
    let scratch = caltrain::Scratch::at(
        std::env::temp_dir().join(format!("ex-ios-held-files-{}", std::process::id())),
    );
    let app = &scratch.0;
    fs::create_dir_all(app).unwrap();
    let row = |gap| format!("    column testId=\"sample\" row-gap={gap}\n      text \"Row\"\n");
    let source = app.join("app.contract");
    fs::write(&source, "use Row from \"./row.contract\" by platform\ncomponent App\n  view\n    column testId=\"root\" row-gap=1\n      Row()\n").unwrap();
    for (file, gap) in [("row.contract", 2), ("row.ios.contract", 3)] {
        fs::write(
            app.join(file),
            format!("component Row\n  view\n{}", row(gap)),
        )
        .unwrap();
    }
    let style = |id: &str, value: &str| Record::SetStyle {
        test_id: id.into(),
        property: "row-gap".into(),
        value: value.into(),
    };
    let prepare = |record, held: &edit::Texts, built: &str| {
        let digest = exact_session_host::revision_of(&[], built.as_bytes());
        edit::prepare_style(&source, &record, held, None, Some(&digest))
    };
    let ios = fs::read_to_string(app.join("row.ios.contract")).unwrap();
    let first = prepare(style("sample", "16"), &vec![], &ios).unwrap();
    assert_eq!(first.place().file, "row.ios.contract");
    assert!(first.after.contains(&row(16)));

    // The next edit reads the held text, and an edit of another file leaves it alone.
    let held = vec![(first.path.clone(), first.after.clone())];
    let next = prepare(style("sample", "20"), &held, &first.after).unwrap();
    assert!(next.before == first.after && next.after.contains(&row(20)));
    let entry = fs::read_to_string(&source).unwrap();
    let root = prepare(style("root", "5"), &held, &entry).unwrap();
    assert_eq!(root.place().file, "app.contract");

    // The edit names text, or an element, that the captured app never had.
    for (id, built) in [("sample", ios.as_str()), ("added-later", entry.as_str())] {
        let stale = prepare(style(id, "8"), &held, built).unwrap_err();
        assert!(stale.message.contains("stale source preimage"), "{stale:?}");
    }
}

/// The shared file's own import is not loaded where the iOS file replaces it (LLP 1091).
#[test]
fn a_token_edit_compiles_the_ios_file() {
    let scratch = caltrain::Scratch::at(
        std::env::temp_dir().join(format!("ex-ios-token-file-{}", std::process::id())),
    );
    let app = &scratch.0;
    fs::create_dir_all(app).unwrap();
    let row = "component Row\n  view\n    text \"Row\" color=\"ink\"\n";
    for (file, text) in [
        (
            "app.contract",
            "use Row from \"./row.contract\" by platform\ncomponent App\n  view\n    Row()\n",
        ),
        (
            "row.contract",
            &format!("use Gone from \"./gone.contract\"\n{row}"),
        ),
        ("row.ios.contract", row),
        (
            "app.forma",
            "forma row\n\ntheme\n  ink = #1d4ed8  scheme=fixed\n",
        ),
    ] {
        fs::write(app.join(file), text).unwrap();
    }
    let source = app.join("app.contract");
    let plan = contract::CompileSession::for_target(Some(edit::TARGET))
        .compile_path(&source)
        .unwrap();
    fs::write(app.join("hello.plan"), plan.encode()).unwrap();
    let (design, publication, _) = design::prepare(app, &source, None, "ink", "#b91c1c").unwrap();
    assert!(design.contains("#b91c1c") && publication.is_some());
}
