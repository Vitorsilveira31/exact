use super::diagnostics::App as TempApp;

#[test]
fn seeded_external_exact_respects_closed_pages_and_local_routes() {
    let app = TempApp::new("exact-siblings");
    let source = r#"routes nav:
  lookup "/de/whois-lookup" render=build
  domain "/domain-extensions/:tld" render=build pages=["com"]
  empty "/empty/:id" render=build pages=[]
  item "/items/:id" render=request
  redirect "/old/:id" -> item
  notfound render=build
component App:
  view:
    link href="/de?from=app#top":
      text "Language"
"#;
    let path = app.write("app.contract", source);
    let check = |extra: &str| {
        app.write(
            "app.json",
            &serde_json::json!({
                "app":{"id":"dev.exact.search","name":"Search"},
                "web_routes":{"external_paths":["/docs"],"external_exact":["/", "/de", extra]}
            })
            .to_string(),
        );
        let report = contract::check_path(&path);
        let build = contract::compile_path_mapped_with_omissions(&path, false).map(drop);
        if report.ok {
            build.unwrap();
            return None;
        }
        let message = &report.diagnostics[0].error.message;
        assert!(message.contains("external_exact"), "{extra}: {message}");
        assert!(message.ends_with(&build.unwrap_err()[0].message), "{extra}");
        Some(message.clone())
    };
    for allowed in ["/domain-extensions/statistics", "/empty/id", "/de/other"] {
        assert_eq!(check(allowed), None);
    }
    for bad in [
        "//host",
        "rel",
        "/de/",
        "/d%65",
        "/a\\b",
        "/a b",
        "/a\t",
        "/a\x7f",
        "/a/.",
        "/../a",
        "/a?q",
        "/a#b",
        "/assets/x",
        "/docs/x",
        "/de",
    ] {
        assert!(check(bad).is_some(), "{bad}");
    }
    let overlaps = |entry: &str, pattern: &str| {
        let message = check(entry).expect(entry);
        assert!(
            message.contains(entry) && message.contains(pattern),
            "{message}"
        );
    };
    for (entry, pattern) in [
        ("/de/whois-lookup", "/de/whois-lookup"),
        ("/domain-extensions/com", "/domain-extensions/:tld"),
        ("/items/x", "/items/:id"),
        ("/old/x", "/old/:id"),
    ] {
        overlaps(entry, pattern);
    }
    app.write(
        "app.contract",
        &source.replace(
            "redirect \"/old/:id\" -> item",
            "redirect \"/old\" -> lookup",
        ),
    );
    overlaps("/old", "/old");
    app.write("app.contract", &source.replace("/old/:id", "/%6Fld/:id"));
    overlaps("/old/x", "/%6Fld/:id");
    app.write(
        "app.contract",
        &source.replace("render=build pages=[\"com\"]", "render=request"),
    );
    overlaps("/domain-extensions/statistics", "/domain-extensions/:tld");
    app.write("app.contract", &source.replace("/de/whois-lookup", "/"));
    assert!(check("/other").unwrap().contains("matches /"));
    app.write(
        "app.contract",
        "component App:\n  view:\n    text \"Root\"\n",
    );
    assert!(check("/other").unwrap().contains("serves /"));
}

#[test]
fn seeded_external_paths_refuse_the_path_a_redirect_serves() {
    let app = TempApp::new("exact-served-redirects");
    let mut failed = Vec::new();
    for (key, entry, redirect, refused) in [
        ("external_exact", "/de", "/old/../de", true),
        ("external_exact", "/", "/.", true),
        (
            "external_exact",
            "/domain-extensions/statistics",
            "/old/../domain-extensions/statistics",
            true,
        ),
        ("external_exact", "/de/one", "/old/../de/:id", true),
        ("external_exact", "/de/one", "/old/../d%65/:id", true),
        ("external_exact", "/de", "/old/%2E./de#top", true),
        ("external_paths", "/whois", "/old/../whois/x", true),
        ("external_paths", "/whois", "/old/../whois/:id", true),
        // The host keeps a literal escape and the slash a final dot leaves, and
        // a capture needs a value.
        ("external_exact", "/de", "/old/../d%65", false),
        ("external_exact", "/de", "/de/.", false),
        ("external_exact", "/de", "/old/../de/:id", false),
    ] {
        let path = app.write(
            "app.contract",
            &format!(
                r#"routes nav:
  lookup "/de/whois-lookup" render=build
  domain "/domain-extensions/:tld" render=build pages=["com"]
  redirect "{redirect}" -> lookup
  notfound render=build
component App:
  view:
    text "Search"
"#
            ),
        );
        app.write(
            "app.json",
            &serde_json::json!({
                "app":{"id":"dev.exact.search","name":"Search"},
                "web_routes":{key:[entry]}
            })
            .to_string(),
        );
        let report = contract::check_path(&path);
        let build = contract::compile_path_mapped_with_omissions(&path, false).map(drop);
        // The prefix refusal names the redirect alone.
        let named = |message: &str| {
            message.contains(key)
                && message.ends_with(redirect)
                && (key == "external_paths" || message.contains(&format!("Remove {entry} from")))
        };
        let checked = match report.diagnostics.first() {
            Some(d) => refused && named(&d.error.message),
            None => !refused,
        };
        let built = match &build {
            Err(errors) => refused && named(&errors[0].message),
            Ok(()) => !refused,
        };
        if !checked || !built {
            failed.push(format!(
                "{key} {entry} with redirect {redirect}: check ok {}, build ok {}",
                report.ok,
                build.is_ok()
            ));
        }
    }
    assert!(failed.is_empty(), "{failed:#?}");
}
