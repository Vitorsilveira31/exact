use super::*;

#[test]
fn projection_classifies_static_routes_without_decoding_pages_again() {
    let entry = Path::new("../apps/web-fixture/static-blog/app.contract");
    let (raw, _) = contract::compile_path_mapped(entry).unwrap();
    let plan = Plan::new(&raw);
    plan.route_table();
    // Keep the checked route table but remove the encoded list to catch a second decode.
    let mut booted = raw.clone();
    booted.routes[1].pages_args.len = 0;
    let projected = Plan::for_projection(&plan, &booted);
    assert!(crate::static_pages::has_static_pages(&projected));
    assert!(is_candidate(&projected, "/articles/layout-solvers"));
}

#[test]
fn persisted_slot_and_parameterized_build_route_report_exact_outcomes() {
    let dir = tempfile::tempdir().unwrap();
    let entry = dir.path().join("app.contract");
    std::fs::write(
        &entry,
        "routes nav\n  a \"/\" render=build\n  item \"/items/:id\"\n  notfound render=build\ncomponent Routes\n  state prefs = 0 persist\n  view\n    column\n      if top(nav).name == \"a\"\n        text \"Static\"\n      if top(nav).name == \"item\"\n        text `${prefs}`\n",
    )
    .unwrap();
    let (mut raw, map) = contract::compile_path_mapped(&entry).unwrap();
    // Parameterized route stays non-candidate even if marked RenderPolicy::Build.
    raw.routes[1].render = RenderPolicy::Build;
    let plan = Plan::new(&raw);
    assert_eq!(
        prove(&plan, &map, dir.path(), "/items/1", None),
        Proof::NotCandidate
    );
    assert_eq!(prove(&plan, &map, dir.path(), "/", None), Proof::Static);
    assert!(!is_candidate(&plan, "/items/1"));
    assert!(is_candidate(&plan, "/"));

    // When the static route visibly reads a persisted slot, it refuses with Slot::Persist.
    let reading = dir.path().join("reading.contract");
    std::fs::write(
        &reading,
        "routes nav\n  a \"/\" render=build\n  notfound render=build\ncomponent Routes\n  state prefs = 0 persist\n  view\n    column\n      if top(nav).name == \"a\"\n        if prefs > 0\n          text \"Returning\"\n        text \"Static\"\n",
    )
    .unwrap();
    let (raw_reading, map_reading) = contract::compile_path_mapped(&reading).unwrap();
    let plan_reading = Plan::new(&raw_reading);
    assert_eq!(
        prove(&plan_reading, &map_reading, dir.path(), "/", None),
        Proof::Refused(Reason::Slot {
            slot: "prefs".into(),
            why: SlotReason::Persist,
        })
    );
}

#[test]
fn prove_checks_route_candidacy_and_per_route_resources() {
    let dir = tempfile::tempdir().unwrap();
    let entry = dir.path().join("app.contract");
    std::fs::write(
        &entry,
        "type Item = {\n  title: string,\n}\nsource readItem() -> Item:\n  url \"https://example.test/item\"\nroutes nav:\n  home \"/\"\n  about \"/about\" render=build\ncomponent Routes:\n  resource item = readItem() when top(nav).name == \"home\" as shape Item else empty()\n  view:\n    column:\n      if top(nav).name == \"home\":\n        text item.title\n      if top(nav).name == \"about\":\n        text \"About\"\n",
    )
    .unwrap();
    let (raw, map) = contract::compile_path_mapped(&entry).unwrap();
    let plan = Plan::new(&raw);
    for (url, expected) in [
        ("/", Proof::NotCandidate),
        ("/unmatched", Proof::NotCandidate),
        ("/about", Proof::Static),
    ] {
        assert_eq!(is_candidate(&plan, url), expected == Proof::Static, "{url}");
        assert_eq!(prove(&plan, &map, dir.path(), url, None), expected, "{url}");
    }
}

#[test]
fn a_gate_on_a_pending_flag_keeps_the_route_active() {
    let request = Proof::Refused(Reason::PendingRequest {
        resource: Some("next".into()),
    });
    let timer = Proof::Refused(Reason::Timer {
        task: Some("leave".into()),
    });
    for (input, expected) in [
        (
            r#"resource next = read("b") when pending(search) as shape string"#,
            request,
        ),
        (
            "task leave when !pending(detail):\n    after(500, go)",
            timer,
        ),
        (
            r#"resource next = read("b") when failed(search) as shape string"#,
            Proof::Static,
        ),
    ] {
        let dir = tempfile::tempdir().unwrap();
        let entry = dir.path().join("app.contract");
        let source = format!(
            r#"source read(key: string) -> string:
  url "https://example.test/{{key}}"
routes nav:
  home "/"
  about "/about" render=build
component Routes:
  state asked = false
  resource search = read("a") when asked as shape string
  resource detail = read("c") when top(nav).name == "home" as shape string
  {input}
  action go:
    asked = true
  view:
    column:
      if top(nav).name == "home":
        button "Ask" press=go
        text detail
      if top(nav).name == "about":
        text "About"
"#
        );
        std::fs::write(&entry, source).unwrap();
        let (raw, map) = contract::compile_path_mapped(&entry).unwrap();
        let proof = prove(&Plan::new(&raw), &map, dir.path(), "/about", None);
        assert_eq!(proof, expected, "{input}");
    }
}

#[test]
fn a_component_is_static_only_where_its_values_are() {
    let dir = tempfile::tempdir().unwrap();
    let entry = dir.path().join("app.contract");
    std::fs::write(
        &entry,
        "routes nav\n  a \"/\" render=build\n  b \"/b\" render=build\n  notfound render=build\ncomponent Routes\n  view\n    column\n      if top(nav).name == \"a\"\n        Mark(words=top(nav).fragment)\n        Mark(words=\"x\")\n      if top(nav).name == \"b\"\n        Mark(words=\"y\")\n        Mark(words=\"z\")\ncomponent Mark(words: string)\n  view\n    text words\n",
    )
    .unwrap();
    let (raw, map) = contract::compile_path_mapped(&entry).unwrap();
    let plan = Plan::new(&raw);
    assert!(!plan.component_uses.is_empty(), "the component is shared");
    let proof = |url| prove(&plan, &map, dir.path(), url, None);
    assert!(matches!(proof("/"), Proof::Refused(_)));
    assert_eq!(proof("/b"), Proof::Static);
}
