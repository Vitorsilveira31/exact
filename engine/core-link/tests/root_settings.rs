const EDITOR: &str = r#"routes nav:
  home "/":
    editor "/editor"
component App:
  state draft = "" persist
  action edit:
    openWindow("/editor")
  view:
    main navigationKey=`${top(nav).id}`:
      button "Edit" press=edit
        text draft
"#;

#[test]
fn android_links_the_store_for_persisted_slots_and_shares_it_between_windows() {
    let path = std::env::temp_dir().join(format!("exact-settings-{}.plan", std::process::id()));
    let hello = include_str!("../../../apps/hello/app.contract");
    let count = |marker| {
        format!("component App\n  state count = 0{marker}\n  view\n    text `${{count}}`\n")
    };
    for (source, expected) in [
        (hello.to_owned(), "0 0"),
        (count(""), "0 0"),
        (count(" persist"), "1 0"),
        (EDITOR.to_owned(), "1 1"),
        (EDITOR.replace(" persist", ""), "0 0"),
    ] {
        std::fs::write(&path, contract::compile(&source).unwrap().encode()).unwrap();
        let result = std::process::Command::new(env!("CARGO_BIN_EXE_exact-core-link"))
            .args(["--has-root-settings", "--has-shared-settings"])
            .arg(&path)
            .output()
            .unwrap();
        std::fs::remove_file(&path).unwrap();
        assert!(result.status.success(), "{result:?}");
        let answers = String::from_utf8(result.stdout).unwrap();
        assert_eq!(
            answers.split_whitespace().collect::<Vec<_>>().join(" "),
            expected,
            "{source}"
        );
    }
}
