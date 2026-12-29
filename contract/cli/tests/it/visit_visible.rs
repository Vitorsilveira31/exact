use std::path::Path;

const READER: &str = r#"source loadItem(id: string) -> string:
  url "https://notes.example/items/{id}"

routes nav:
  home "/" Home
  reader "/reader" split Reader empty=Note:
    note "/note" Note

component App:
  view:
    main navigationKey=`${top(nav).id}`:
      outlet

component Home:
  view:
    text "Home"

component Reader:
  resource item = loadItem("a") when visitVisible() as shape string else empty()
  view:
    column:
      text item
      Timer()

component Timer:
  state beats = 0
  action beat:
    beats = beats + 1
  task clock when beats < 9 && visitVisible():
    every(1000, beat)
  view:
    text `${beats}`

component Note:
  view:
    text "Note"
"#;

/// The findings of `target`, with and without the source.
fn refusals(source: &str, target: &str) -> [Vec<(String, u32, String)>; 2] {
    let path = Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
    let saved = exact_plan::Plan::decode(&plan.encode()).unwrap();
    [(&plan, Some(&map)), (&saved, None)].map(|(plan, map)| {
        let errors = contract::check_plan_target(plan, target, map, path);
        let errors = errors.err().unwrap_or_default().into_iter();
        errors
            .map(|e| (e.id.to_string(), e.span.line, e.message))
            .collect()
    })
}

#[test]
fn hosts_without_the_engine_refuse_visit_visible_by_name() {
    let source = READER.replace(" split Reader empty=Note", " Reader");
    for target in ["ios", "macos", "android", "linux", "windows"] {
        assert_eq!(refusals(&source, target), [vec![], vec![]], "{target}");
    }
    let [mapped, saved] = refusals(&source, "web");
    let [visible, task] = mapped.as_slice() else {
        panic!("{mapped:?}")
    };
    assert!(
        visible.2.contains("`visitVisible()`") && visible.1 == 19,
        "{visible:?}"
    );
    assert!(
        task.2.contains("a task in a component on a page") && task.1 == 23,
        "{task:?}"
    );
    assert!(saved.len() == 1 && saved[0].2 == visible.2, "{saved:?}");

    let always = source
        .replace(" when visitVisible()", "")
        .replace(" && visitVisible()", "");
    let [mapped, _] = refusals(&always, "web");
    assert_eq!(mapped, [task.clone()]);
    // A task of the root component runs in a browser.
    let root = always.replace("      outlet\n", "      outlet\n      Timer()\n");
    let root = root.replace("      text item\n      Timer()\n", "      text item\n");
    assert_eq!(refusals(&root, "web"), [vec![], vec![]]);
}

#[test]
fn a_host_that_shows_one_screen_of_a_split_refuses_visit_visible() {
    for target in ["ios", "macos", "linux", "windows"] {
        assert_eq!(refusals(READER, target), [vec![], vec![]], "{target}");
    }
    for errors in refusals(READER, "android") {
        let [(id, _, message)] = errors.as_slice() else {
            panic!("{errors:?}")
        };
        assert_eq!(id, "route-split-target");
        assert!(message.contains("`visitVisible()` cannot follow the panes"));
    }
}

#[test]
fn visit_visible_is_read_only_in_the_when_of_a_page() {
    let refused = |from: &str, to: &str| {
        let source = READER.replacen(from, to, 1);
        assert_ne!(source, READER);
        contract::compile(&source).unwrap_err()
    };
    for (from, to) in [
        ("text \"Home\"", "text (visitVisible() ? \"a\" : \"b\")"),
        ("visitVisible()", "visitVisible(1)"),
        (
            "component App:\n",
            "component App:\n  state n = 0\n  action beat:\n    n = n + 1\n  task clock when visitVisible():\n    every(1000, beat)\n",
        ),
    ] {
        assert_eq!(refused(from, to).id, "type-visit-visible", "{to}");
    }
    let outside = refused("      outlet\n", "      outlet\n      Timer()\n");
    assert_eq!(outside.id, "syntax-visit-visible");
    assert!(
        outside.message.contains("`Timer` is also used outside"),
        "{outside}"
    );
}

#[test]
fn an_app_can_have_its_own_visit_visible() {
    let source = READER.replace(
        "component App:",
        "fn visitVisible() -> bool = true\n\ncomponent App:",
    );
    let plan = contract::compile(&source).unwrap();
    assert_eq!(plan.covered_slot(), None);
    assert!(contract::compile(READER).unwrap().covered_slot().is_some());
}

#[test]
fn a_preview_shows_a_visible_page() {
    let source = format!("{READER}\npreview \"Timer\":\n  Timer()\n");
    let app = Path::new("app.contract");
    let report = contract::verify_previews_path_json(app, None, Some(&source)).unwrap();
    assert_eq!(report["ok"], true, "{report}");
}

/// In its own file, the component is the first one, as the root of an app is.
#[test]
fn a_preview_in_the_file_of_a_component_shows_a_visible_page() {
    let dir = std::env::temp_dir().join(format!("exact-visible-preview-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let (app, timer) = READER.split_once("component Timer:").unwrap();
    let (timer, note) = timer.split_once("component Note:").unwrap();
    let app = format!("use Timer from \"./timer.contract\"\n\n{app}component Note:{note}\npreview \"Reader\":\n  Timer()\n");
    let timer = format!("component Timer:{timer}\npreview \"Timer\":\n  Timer()\n");
    std::fs::write(dir.join("app.contract"), app).unwrap();
    std::fs::write(dir.join("timer.contract"), timer).unwrap();
    for file in ["app.contract", "timer.contract"] {
        let path = dir.join(file);
        let report = contract::verify_previews_path_json(&path, None, None).unwrap();
        assert_eq!(report["ok"], true, "{file}: {report}");
        assert_eq!(report["previews"][0]["status"], "ok", "{file}: {report}");
    }
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn the_engines_own_list_gives_no_warning() {
    let source = READER.replace(
        "  resource item = loadItem(\"a\") when visitVisible() as shape string else empty()\n",
        "",
    );
    let source = source.replace("      text item\n", "");
    let plan = contract::compile(&source).unwrap();
    let warnings = contract_lower::termination::plan_warnings(&plan);
    assert!(warnings.is_empty(), "{warnings:?}");
}

#[test]
fn a_role_in_a_timed_component_is_named() {
    let source = READER.replace("    text `${beats}`", "    text `${beats}` role=\"timer\"");
    let refused = contract::compile(&source).unwrap_err();
    assert_eq!(refused.id, "syntax-child-request-place");
    assert!(refused.message.contains("Move `role`"), "{refused}");
    let around = READER.replace(
        "      Timer()\n",
        "      row role=\"timer\":\n        Timer()\n",
    );
    contract::compile(&around).unwrap();
}

const SCREEN: &str = r#"routes nav:
  reader "/" Reader
component App:
  view:
    main navigationKey=`${top(nav).id}`:
      outlet
component Reader:
  state beats = 0
  action beat:
    beats = beats + 1
  task clock when visitVisible():
    every(1000, beat)
  view:
    text `${beats}`
"#;

#[test]
fn a_route_can_run_a_task_in_its_visit_but_a_child_needs_state() {
    let reader = SCREEN;
    let path = std::env::temp_dir().join(format!("reader-{}.contract", std::process::id()));
    std::fs::write(&path, reader).unwrap();
    let (_, map) = contract::compile_path_for_verification(&path).unwrap();
    std::fs::remove_file(path).unwrap();
    assert_eq!(map.caller_record_count(), 0);

    let (screen, timer) = reader.split_once("  task clock").unwrap();
    let timer = timer.replace("text `${beats}`", "text \"tick\"");
    let child = format!("{screen}  view:\n    column:\n      Timer(beat=beat)\ncomponent Timer(beat: action):\n  task clock{timer}");
    let error = contract::compile(&child).unwrap_err();
    assert_eq!(error.id, "syntax-child-request-place");
    assert!(
        error.message.contains("declare a `state` in `Timer`"),
        "{error}"
    );

    for target in ["ios", "macos", "android", "linux", "windows"] {
        assert_eq!(refusals(reader, target), [vec![], vec![]], "{target}");
    }
    let always = reader.replace("when visitVisible()", "mount");
    for errors in refusals(&always, "web") {
        assert!(errors
            .iter()
            .any(|e| e.2.contains("a task in a component on a page")));
    }
}

#[test]
fn screen_task_remedies_name_the_missing_state_or_option() {
    let empty = SCREEN
        .replace("  state beats = 0\n", "")
        .replace("    beats = beats + 1", "    nav = push(nav, \"/\")")
        .replace("text `${beats}`", "text \"Reader\"");
    for (source, remedy) in [
        (empty, "declare a `state` in `Reader`"),
        (
            SCREEN.replace("1000, beat", "1000, beat, wait=idle"),
            "`wait=`",
        ),
        (
            SCREEN.replace("1000, beat", "1000, beat, tolerance=50"),
            "`tolerance=`",
        ),
    ] {
        let error = contract::compile(&source).unwrap_err();
        assert_eq!(error.id, "syntax-child-request-place");
        assert!(error.message.contains(remedy), "{error}");
    }
}
