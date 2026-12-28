//! Which route owns a URL that more than one route can match.
use super::*;

#[test]
fn a_shared_url_admits_redirects_and_typed_parameters() {
    let app = TempApp::new("reserved-options");
    app.write(
        "app.json",
        r#"{"app":{"id":"dev.exact.items","name":"Items"}}"#,
    );
    let check = |rows: &str| {
        let source = format!(
            r#"routes nav:
  home "/"
  {rows}
component App:
  view:
    text top(nav).name
"#
        );
        let path = app.write("app.contract", &source);
        let report = contract::check_path(&path);
        let published = contract::compile_path_mapped_with_omissions(&path, false).map(drop);
        let error = report.diagnostics.into_iter().next().map(|d| d.error);
        assert_eq!(published.err().map(|e| e[0].clone()), error, "{rows}");
        error
    };
    let page_and_items = "create \"/items/new\"\n  item \"/items/:id\"";
    let captures = "studio \"/studio/:id\"\n  search \"/:ws/search\"";
    let typed_path = r#"order "/orders/:number: uint""#;
    for row in [
        r#"redirect "/old/:id/all" -> home"#,
        r#"order "/orders" ?page: uint = 1"#,
        r#"find "/find" ?q: string"#,
    ] {
        assert_eq!(check(&format!("{page_and_items}\n  {row}")), None);
        assert_eq!(check(&format!("{captures}\n  {row}")), None);
    }
    assert_eq!(check(&format!("{page_and_items}\n  {typed_path}")), None);
    assert_eq!(check(&format!("{captures}\n  {typed_path}")), None);
    let error = check("studio \"/studio/:id: uint\"\n  any \"/:ws/:id\"").unwrap();
    assert_eq!((error.id.as_str(), error.span.line), ("route-pattern", 4));
    let why = "studio and any both match /studio/0. Two routes with parameters can share a URL only if all of these parameters are text, and studio takes :id as uint.";
    assert!(error.message.contains(why), "{error:?}");

    // The types of these pairs admit no common URL. A route is chosen before they are read.
    let number = r#"number "/:id: uint/x""#;
    let fresh = r#"fresh "/new/:tab""#;
    assert_eq!(check(&format!("{fresh}\n  {number}")), None);
    let why = check(&format!("{number}\n  {fresh}")).unwrap().message;
    let shape = "/new/x is an address of fresh, but number comes first and has the same shape.";
    assert!(why.starts_with(shape), "{why}");
    assert!(why.ends_with("Declare fresh first."), "{why}");
    // `01` is no `uint`, so neither shape takes an address of the other.
    let zero = "zero \"/:id: uint/01\"\n  fresh \"/new/:n: uint\"";
    assert_eq!(check(zero), None);

    // Neither order works, so the advice is the same for both.
    let search = r#"search "/:ws/42""#;
    let studio = r#"studio "/studio/:id: uint""#;
    for rows in [[search, studio], [studio, search]] {
        let why = check(&rows.join("\n  ")).unwrap().message;
        assert!(why.contains(" both match /studio/42. "), "{why}");
        let typed = "all of these parameters are text, and studio takes :id as uint. Choose disjoint patterns.";
        assert!(why.ends_with(typed), "{why}");
    }
}

#[test]
fn a_shared_url_admits_static_pages_whose_slugs_name_no_literal() {
    let app = TempApp::new("reserved-static");
    app.write(
        "app.json",
        &serde_json::json!({
            "app": {"id": "dev.exact.shop", "name": "Shop"}
        })
        .to_string(),
    );
    let source = r#"routes nav:
  home "/" render=build
  bookmarks "/shop/bookmarks" render=build
  category "/shop/:category"
  guide "/guide/:slug" render=build pages=["intro", "faq"]
  index "/guide/index" render=build
component App:
  view:
    link href=path("category", "figures"):
      text top(nav).name
"#;
    let path = app.write("app.contract", source);
    let publish = || contract::compile_path_mapped_with_omissions(&path, false).map(drop);
    let report = contract::check_path(&path);
    assert!(report.ok, "{:?}", report.diagnostics);
    publish().unwrap();
    let shadowed = source.replace("\"figures\"", "\"bookmarks\"");
    app.write("app.contract", &shadowed);
    let report = contract::check_path(&path);
    assert_eq!(report.diagnostics[0].error.id, "route-unknown");
    assert_eq!(publish().unwrap_err()[0].id, "route-unknown");
    let claimed = source.replace(
        r#"guide "/guide/:slug" render=build pages=["intro", "faq"]"#,
        r#"guide "/shop/:slug" render=build pages=["bookmarks"]"#,
    );
    app.write("app.contract", &claimed);
    let report = contract::check_path(&path);
    assert_eq!(report.diagnostics[0].error.id, "route-pages-collision");
    assert_eq!(publish().unwrap_err()[0].id, "route-pages-collision");
}

#[test]
fn seeded_overlaps_name_the_conflicting_routes_and_shared_url() {
    let app = TempApp::new("route-owner");
    let studio = r#""/studio/:id""#;
    let search = r#""/:ws/search""#;
    let page = r#""/:ws/studio/:id""#;
    let check = |a: &str, b: &str, reserved: bool, refusal: Option<&str>| {
        app.write(
            "app.json",
            &serde_json::json!({
                "app":{"id":"dev.exact.workspace","name":"Workspace"},
                "web_routes":{"reserved_literals":reserved}
            })
            .to_string(),
        );
        let src = format!(
            r#"routes nav:
  root "/"
    first {a}
    second {b}
component App:
  view:
    text top(nav).name
"#
        );
        let path = app.write("app.contract", &src);
        let report = contract::check_path(&path);
        let publish = contract::compile_path_mapped_with_omissions(&path, false);
        if let Some(detail) = refusal {
            assert!(!report.ok, "{src}");
            let error = &report.diagnostics[0].error;
            assert_eq!(publish.err().unwrap()[0], *error);
            for expected in ["first", "second", "both match /", detail] {
                assert!(error.message.contains(expected), "{src} {error:?}");
            }
            if a == search && b == studio {
                assert!(error.message.contains("Declare second first."));
            }
        } else {
            assert!(report.ok && publish.is_ok(), "{src}");
        }
    };
    for (a, b, shared) in [
        (studio, search, "/studio/search"),
        (r#""/:ws/studio/reports""#, page, "/x/studio/reports"),
    ] {
        for reserved in [false, true] {
            check(a, b, reserved, None);
            check(b, a, reserved, Some(shared));
        }
    }
    let refuse = |a, b, detail| check(a, b, false, Some(detail));
    let plain = "plain literal segments";
    refuse(r#""/%2B/:id""#, search, plain);
    refuse(r#""/é/:id""#, search, plain);
    refuse(studio, r#""/:ws/a%2Bb""#, plain);
    refuse(r#""/a%20b/studio/:id""#, r#""/a%20b/:ws/search""#, plain);
    refuse(
        r#""/a%20b/:ws/search""#,
        r#""/a b/studio/:id""#,
        "/a%20b/studio/search",
    );
    let mixed = r#""/:ws/search"
    extra "/a/%2B/:id""#;
    refuse(studio, mixed, plain);
    let shared = "/studio/search";
    refuse(page, r#""/:space/studio/:key""#, "/x/studio/x");
    refuse(r#""/:ws/:id""#, r#""/studio/search""#, shared);
    refuse(r#""/studio/:id: uint""#, r#""/:ws/:number""#, "/studio/0");
    check(r#""/studio/:id: string""#, search, false, None);
    let page_list = r#""/studio/:key" render=build pages=["one"]"#;
    let searches = r#""/:ws/search" render=build pages=["studio"]"#;
    refuse(studio, page_list, "/studio/one");
    refuse(studio, searches, shared);
    let with_literal = r#""/studio/:id"
    create "/items/new"
    item "/items/:id""#;
    for pages in ["[]", r#"["intro"]"#] {
        let mixed = format!(
            r#"{search}
    guide "/guide/:slug" render=build pages={pages}"#
        );
        check(with_literal, &mixed, false, Some(shared));
    }
    let src = r#"routes nav:
  root "/"
  second "/:ws/search"
  redirect "/studio/:ws" -> second
component App:
  view:
    text top(nav).name
"#;
    let path = app.write("app.contract", src);
    let error = &contract::check_path(&path).diagnostics[0].error;
    assert_eq!(error.id, "route-redirect");
    for expected in ["/studio/:ws", "second", "/studio/search"] {
        assert!(error.message.contains(expected), "{error:?}");
    }
}

#[test]
fn named_paths_refuse_injected_and_numeric_values_that_change_the_owner() {
    let app = TempApp::new("route-owner-values");
    app.write(
        "app.json",
        r#"{"app":{"id":"dev.exact.workspace","name":"Workspace"}}"#,
    );
    for (literal, value) in [("studio", "ws"), ("1e-7", "0.0000001")] {
        let src = format!(
            r#"routes nav:
  root "/"
    special "/{literal}/:id"
    search "/:ws/search"
component App:
  provide:
    ws = "studio"
  view:
    Child()
component Child:
  inject:
    ws: string
  view:
    link href=path("search", {value}):
      text "Open"
"#
        );
        let path = app.write("app.contract", &src);
        let report = contract::check_path(&path);
        assert!(!report.ok, "accepted path(\"search\", {value})");
        let error = &report.diagnostics[0].error;
        assert_eq!(error.id, "route-unknown");
        assert!(error
            .message
            .contains(&format!("/{literal}/search is reserved for special")));
    }
}

#[test]
fn a_free_constant_path_needs_no_ownership_test() {
    let app = TempApp::new("route-no-guard");
    app.write(
        "app.json",
        r#"{"app":{"id":"dev.exact.workspace","name":"Workspace"}}"#,
    );
    for (value, guarded) in [(r#""acme""#, false), ("workspace", true)] {
        let src = format!(
            r#"routes nav:
  root "/"
    studio "/studio/:id"
    search "/:ws/search"
component App:
  state workspace = "acme"
  action find:
    nav = push(nav, path("search", {value}))
  view:
    button "Find" press=find
"#
        );
        let path = app.write("app.contract", &src);
        let (plan, _) = contract::compile_path_mapped_with_omissions(&path, false).unwrap();
        let checks = plan
            .actions
            .iter()
            .flat_map(|a| crate::exact_runner::vm::instructions(plan.code(a.body)))
            .filter(|op| op.as_ref().unwrap().op == Opcode::JumpIfFalse)
            .count();
        assert_eq!(checks, usize::from(guarded), "{src}");
    }
}

#[test]
fn seeded_external_paths_cannot_claim_local_or_ambiguous_urls() {
    let app = TempApp::new("external-paths");
    let source = r#"routes nav:
  home "/"
  about "/about" render=build
  item "/items/:id"
  guide "/guide/:slug" render=build pages=["one"]
  redirect "/old/:id" -> item
component App:
  view:
    link href="/docs/start":
      text "Start"
"#;
    let path = app.write("app.contract", source);
    let declare = |paths: &[&str]| {
        app.write(
            "app.json",
            &serde_json::json!({
                "app":{"id":"dev.exact.paths","name":"Paths"},
                "web_routes":{"external_paths": paths}
            })
            .to_string(),
        );
    };
    let publish = || contract::compile_path_mapped_with_omissions(&path, false).map(drop);
    declare(&["/docs", "/API/v1.0-a_~"]);
    assert!(contract::check_path(&path).ok);
    publish().unwrap();
    for invalid in [
        "/",
        "docs",
        "//host",
        "/docs?key",
        "/docs#id",
        "/a//b",
        "/a/.",
        "/a/..",
        "/a:b",
        "/á",
        "/foo bar",
        "/a\\b",
        "/d%6fcs",
        "/api/%31",
        "/a/%2e%2e",
        "/a%2fb",
        "/a%5Cb",
        "/%FF",
        "/%ZZ",
        "/%61ssets",
        "/__exact_dev",
        "/routes.json",
        "/.well-known/exact-agent.json",
        "/assets/icon.png",
        "/about",
        "/about/index.html",
        "/items",
        "/items/one",
        "/guide/one",
        "/guide/one/index.html",
        "/old/1",
        "/docs",
        "/%64ocs/",
        "/docs/start",
    ] {
        declare(&["/docs", invalid]);
        let report = contract::check_path(&path);
        let error = report.diagnostics.into_iter().next().expect(invalid).error;
        assert!(
            error.message.contains("external_paths"),
            "{invalid}: {error:?}"
        );
        let published = publish().unwrap_err();
        assert!(error.message.ends_with(&published[0].message), "{invalid}");
    }
    declare(&["/docs"]);
    app.write("app.contract", &source.replace("/about", "/d%6Fcs"));
    let check = contract::check_path(&path);
    assert_eq!(check.diagnostics[0].error.id, "app-manifest");
    assert_eq!(publish().unwrap_err()[0].id, "app-manifest");
    for (href, expected) in [
        (r#""/d%6fcs/start""#, "type-link-href"),
        (r#""/docs/a%20b""#, "type-link-href"),
        (r#""/x:/../docs?q=1""#, "type-link-href"),
        (r#""/docs/x:/../../typo""#, "type-link-href"),
        (r#""/doc/start""#, "type-link-href"),
        (r#""/docs2""#, "type-link-href"),
        (r#""/docs%2Fstart""#, "type-link-href"),
        (r#""/%2564ocs""#, "type-link-href"),
        (r#""/docs/../typo""#, "type-link-href"),
        ("`/doc${top(nav).name}`", "route-template"),
        ("`/docs${top(nav).name}`", "route-template"),
        (r"`/docs\\${top(nav).name}`", "route-template"),
        ("`/docs/../${top(nav).name}`", "route-template"),
    ] {
        app.write("app.contract", &source.replace(r#""/docs/start""#, href));
        assert_eq!(
            contract::check_path(&path).diagnostics[0].error.id,
            expected,
            "{href}"
        );
        assert_eq!(publish().unwrap_err()[0].id, expected, "{href}");
    }
}
