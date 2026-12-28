use super::*;

/// A page outside admission links activation's adoption exactly where its cold document mounts
/// a managed control (LLP 1172.011.000 §9): a control mounted later is mounted fresh, and
/// adoption takes only what the first turn finds in the markup. The repeated field puts each
/// page outside admission. One document mounts the fields; its twin holds them under a
/// condition false at the start; a third mounts only a checkbox beside the held fields, which
/// adoption still takes; a fourth holds fields read at `change` as well, whose writer tests the
/// hold only where activation can set it. Seeds of the publisher, each refused by what the
/// page's script links: the fact forced the other way on each page's own hooks, so a mounting
/// page mounts none and a holding page mounts one; then an unknown document and one that
/// mounts a read control, which keep adoption. An admitted page keeps reading its own fact.
#[test]
fn seeded_reference_writer_adopts_only_what_its_cold_document_mounts() {
    let state = "  state draft = \"A\"\n  state shown = false\n  state on = false\n";
    let actions = "  action edit(v: string)\n    draft = v\n  action show\n    shown = true\n  action flip(v: bool)\n    on = v\n";
    let show = "      button press=show\n        text \"Show\"\n";
    let fields = |indent: &str| format!("{indent}for i in [1, 2] key=i\n{indent}  {FIELD}\n");
    let held = format!("      if shown\n{}", fields("        "));
    let checkbox = "      input type=\"checkbox\" checked=on input=flip aria-label=\"On\"\n";
    let plan = |view: &str| {
        let source = format!("component App\n{state}{actions}  view\n    column\n{view}");
        contract::compile(&source).unwrap()
    };
    let linked = |plan: &Plan, ordinary: bool, known: bool, mounted: bool, mounted_reader: bool| {
        let mut hooks = Hooks::for_plan(plan, plan, false, false);
        assert!(hooks.ordinary, "the page is outside admission");
        hooks.ordinary = ordinary;
        let mut cold = ColdControls::default();
        (cold.mounted, cold.mounted_reader) = (mounted, mounted_reader);
        hooks.fresh_only(known, cold);
        let script = writer(&hooks) + &hooks.rows("").record;
        (hooks.activates_early(), adopts(&script))
    };
    let both = held.replace("input=edit", "input=edit change=edit");
    let mut refused = 0;
    for (name, view, mounts) in [
        ("mounted", format!("{}{show}", fields("      ")), true),
        ("held", format!("{held}{show}"), false),
        ("beside a checkbox", format!("{checkbox}{held}{show}"), true),
        ("held, read at change", format!("{both}{show}"), false),
    ] {
        let (html, _) = published(state, actions, &view);
        let compiled = plan(&view);
        let plan = Plan::new(&compiled);
        assert!(admission::outside(&plan), "{name}");
        assert!(html.contains("function controlRun("), "{name}: {html}");
        assert_eq!(html.contains("<input data-k"), mounts, "{name}: {html}");
        let expected = if mounts { ADOPTION.to_vec() } else { vec![] };
        assert_eq!(adopts(&html), expected, "{name}");
        // The page's own fact gives the script the page was published with; forced the
        // other way it gives the other script, which the line above refuses.
        assert_eq!(
            linked(&plan, true, true, mounts, false),
            (mounts, expected.clone()),
            "{name}"
        );
        let seeded = linked(&plan, true, true, !mounts, false);
        assert_ne!(seeded.1, expected, "{name}");
        assert_eq!(seeded.0, !mounts, "{name}");
        refused += 1;
    }
    assert!(both.contains("change=edit"));
    let compiled = plan(&format!("{held}{show}"));
    let plan = Plan::new(&compiled);
    for (known, mounted, mounted_reader) in [(false, false, false), (true, true, true)] {
        let seeded = linked(&plan, true, known, mounted, mounted_reader);
        assert_eq!(seeded, (true, ADOPTION.to_vec()), "{known} {mounted}");
        refused += 1;
    }
    // An admitted page adopts a text field that is read, and no other control.
    assert!(!linked(&plan, false, true, true, false).0);
    assert!(linked(&plan, false, true, true, true).0);
    assert_eq!(refused, 6);
}

/// Over every app under `apps/` that publishes, a page that links the control writer but not its
/// retirement has no managed control a conditional construct holds, by this test's own walk of
/// the plan. The walk counts the pages it judged and fails under a floor.
#[test]
#[ignore = "hourly: every app's control retirement (publishes each app with a writer)"]
fn every_page_without_retirement_holds_its_controls_unconditionally() {
    let apps = std::fs::canonicalize(concat!(env!("CARGO_MANIFEST_DIR"), "/../apps")).unwrap();
    let mut manifests = vec![];
    let mut dirs = vec![apps];
    while let Some(dir) = dirs.pop() {
        for entry in std::fs::read_dir(&dir).unwrap().flatten() {
            let path = entry.path();
            if path.is_dir() && path.file_name().is_some_and(|n| n != "node_modules") {
                dirs.push(path);
            } else if path.file_name().is_some_and(|n| n == "app.json")
                && dir.join("app.contract").exists()
            {
                manifests.push(dir.clone());
            }
        }
    }
    manifests.sort();
    let (mut published, mut judged, mut kept, mut wrong) = (0, 0, 0, vec![]);
    let out = tempfile::tempdir().unwrap();
    for app in &manifests {
        let mut census = crate::census::Census::default();
        let Ok(checked) = crate::compile_publication(&app.join("app.contract"), &mut census) else {
            continue;
        };
        let plan = Plan::new(&checked.0);
        if !crate::projection::nodes::controlled(&plan) {
            continue;
        }
        let options = crate::tests::options(app, &out.path().join("site"));
        let Ok(site) = crate::prepare_checked(&options, &mut census, Some(&checked)) else {
            continue;
        };
        published += 1;
        for (name, bytes) in &site.files {
            if !name.ends_with(".html") {
                continue;
            }
            let html = std::str::from_utf8(bytes).unwrap();
            let verdict = retired(&plan, html).or_else(|| {
                // A split document can link its writer through the shared continuation.
                let regions = site.regions.as_ref()?;
                regions["entries"].get(name)?;
                let path = regions["continuation"].as_str()?.trim_start_matches('/');
                retired(&plan, std::str::from_utf8(&site.files[path]).unwrap())
            });
            match verdict {
                None => continue,
                Some(Ok(retires)) => kept += usize::from(retires),
                Some(Err(())) => wrong.push(format!("{} {name}", app.display())),
            }
            judged += 1;
        }
    }
    eprintln!("apps {} with a writer published {published}, pages judged {judged}, with retirement {kept}", manifests.len());
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
    assert!(
        published >= 15 && judged >= 40 && kept >= 30,
        "{published} {judged} {kept}"
    );
}

/// An input without a declared type supports selection. Explicit types can include
/// fields on which setRangeText throws (LLP 1245).
#[test]
fn single_line_controlled_input_links_caret_preserving_writer() {
    let state = "  state draft = \"abcdef\"\n";
    let actions =
        "  action edit(v: string)\n    draft = v\n  action rewrite\n    draft = \"abcXYZdef\"\n";
    let view = "      input value=draft input=edit aria-label=\"Draft\"\n      button press=rewrite\n        text \"Rewrite\"\n";
    let (html, _) = published(state, actions, view);
    assert!(
        html.contains("function writeTextarea(") && html.contains("writeTextarea(n,n.model);"),
        "controlled single-line <input> must use writeTextarea: {html}"
    );
    let types = "/^(text|search|url|tel|password)$/.test(n.type)";
    assert!(html.contains("n.selectionStart==null") && !html.contains(types));
    let mixed =
        format!("{view}      input type=\"email\" value=draft input=edit aria-label=\"Email\"\n");
    let (html, _) = published(state, actions, &mixed);
    assert!(html.contains(types), "guard selection on a mixed form");
}

#[test]
fn routed_range_input_does_not_emit_click_event_metadata() {
    let source = r#"routes nav:
  home "/":
    detail "/detail"

component App:
  state level = 50
  action setLevel(v: number):
    level = v
  action go:
    nav = push(nav, path("detail"))
  action goBack:
    nav = back(nav)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back":
      for entry in stack(nav) key=entry.id:
        column navigationKey=`${entry.id}`:
          if entry.name == "home":
            input type="range" min=0 max=100 value=level input=setLevel aria-label="Level" testId="level-slider"
            button press=go:
              text `${level}`
          if entry.name == "detail":
            button id="back" press=goBack:
              text "Back"
"#;
    let out = tempfile::tempdir().unwrap();
    let app = out.path().join("app");
    std::fs::create_dir_all(&app).unwrap();
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.routed-range","name":"Routed Range"}}"#,
    )
    .unwrap();
    std::fs::write(app.join("app.contract"), source).unwrap();
    let result = crate::build_unmeasured(&crate::tests::options(&app, &out.path().join("site")));
    assert_eq!(result.exit_code, 0, "{:?}", result.findings);
    let html = std::fs::read_to_string(out.path().join("site/index.html")).unwrap();
    assert!(!html.contains("node.selectionEnd"), "a range has no caret");
    let slider = html
        .find("level-slider\",value:")
        .expect("routed range vnode must be emitted");
    let slice = &html[slider..html.len().min(slider + 300)];
    assert!(
        !slice.contains(r#"event:["click","Listener"]"#),
        "routed range input must not emit click event metadata: {slice}"
    );
}
