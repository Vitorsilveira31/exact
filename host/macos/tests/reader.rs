use exact_macos::{admit_plan, build::emit_links, select::select_for_plan, MacosAppConfig};
#[cfg(target_os = "macos")]
use exact_pkg_webview::artifact_jail::{ARTIFACT_SANDBOX_CSP, IOS_WK_BLOCK_ALL_RULE_LIST_JSON};

fn frame(attrs: &str) -> exact_plan::Plan {
    contract::compile(&format!(
        "component App:\n  view:\n    iframe {attrs} width=480\n"
    ))
    .unwrap()
}

#[test]
fn preparing_a_reader_requires_a_manifest_request_and_a_document() {
    let enabled = r#"{"host":{"macos":{"prewarmReader":true}}}"#;
    let config = MacosAppConfig::parse_json(enabled, "reader").unwrap();
    let cold = MacosAppConfig::defaults_for("reader");
    let passive = frame(r#""data:text/html,Hello" sandbox="""#);
    let text = contract::compile("component App:\n  view:\n    text \"Hello\"\n").unwrap();
    for release in [false, true] {
        let links = |plan, cfg: &MacosAppConfig| emit_links(&select_for_plan(plan, cfg, release)).1;
        assert!(links(&passive, &config).contains("ExactWebViewPreparation("));
        assert!(links(&passive, &config).contains("class ExactWebViewPreparation"));
        assert!(!links(&passive, &cold).contains("ExactWebViewPreparation"));
        assert!(!links(&text, &config).contains("ExactWebViewPreparation"));
    }
    let invalid = enabled.replace("true", r#""yes""#);
    assert!(MacosAppConfig::parse_json(&invalid, "reader").is_err());
}

#[test]
fn bundled_reader_admission_and_selected_hooks_agree() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("message.html"), "<p>Hello</p>").unwrap();
    let plan = frame(r#""/message.html" sandbox="" testId="message""#);
    admit_plan(&plan, dir.path(), false).unwrap();
    let cfg = MacosAppConfig::defaults_for("reader");
    for release in [true, false] {
        let selected = select_for_plan(&plan, &cfg, release);
        let (header, links) = emit_links(&selected);
        assert!(header.contains("webview_sizes") && header.contains("webview_policy"));
        assert!(links.contains("ExactWebViewReader"));
        assert!(!selected.no_std);
        let hello = contract::compile("component App:\n  view:\n    text \"Hello\"\n").unwrap();
        let (header, links) = emit_links(&select_for_plan(&hello, &cfg, release));
        assert!(!header.contains("webview_"));
        assert!(!links.contains("ExactWebViewReader"));
    }
    assert!(admit_plan(&plan, dir.path(), true).is_err());
}

#[test]
fn a_reader_beside_a_virtualized_list_uses_only_worker_handles() {
    let plan = contract::compile(
        r#"component App:
  state rows = range(80)
  view:
    column width="100%":
      list virtualized=true width="100%" height=160:
        for i in rows key=`row-${i}`:
          row width="100%" height=32:
            text `Message ${i}`
      iframe "data:text/html,Hello" sandbox="" width="100%"
"#,
    )
    .unwrap();
    let mut config = MacosAppConfig::defaults_for("Reader");
    let selected = select_for_plan(&plan, &config, true);
    assert!(selected.webview && selected.worker_engine);
    let recipe = |cfg: &MacosAppConfig| {
        exact_macos::build::preview_recipe_args(&plan, cfg, true)
            .unwrap()
            .1
    };
    assert!(recipe(&config)
        .iter()
        .any(|arg| arg.contains("exact_mac_reader")));
    let (header, swift) = emit_links(&selected);
    for source in [header, swift] {
        assert!(source.contains("exact_worker_webview_policy"));
        assert!(source.contains("exact_worker_webview_sizes"));
        assert!(!source.contains("exact_session_webview_"));
    }
    config.worker_engine = false;
    assert!(!recipe(&config)
        .iter()
        .any(|arg| arg.contains("exact_mac_reader")));
    let direct = select_for_plan(&plan, &config, true);
    let (header, swift) = emit_links(&direct);
    assert!(header.contains("exact_session_webview_policy"));
    assert!(swift.contains("exact_session_webview_sizes"));
    assert!(!swift.contains("exact_worker_"));
}

#[test]
fn seeded_reader_reports_load_without_granting_guest_messages() {
    let dir = tempfile::tempdir().unwrap();
    let source = r#"component App:
  state ready = false
  action reveal:
    ready = true
  action receive(data: string):
    ready = data != ""
  view:
    column:
      if !ready:
        text "Reading"
      iframe "data:text/html,First" sandbox="" width=400 load=reveal
      iframe "data:text/html,Second" sandbox="" width=400
"#;
    let plan = contract::compile(source).unwrap();
    admit_plan(&plan, dir.path(), false).unwrap();
    let cfg = MacosAppConfig::defaults_for("reader");
    let selected = select_for_plan(&plan, &cfg, true);
    assert!(selected.captured.is_some_and(|inputs| inputs.shown));
    assert_eq!(selected.reader_loads.len(), 1);
    let (_, swift) = emit_links(&selected);
    assert!(swift.contains("SceneNativeEvent.load"));
    let passive = frame(r#""data:text/html,First" sandbox="""#);
    let (_, swift) = emit_links(&select_for_plan(&passive, &cfg, true));
    assert!(!swift.contains("SceneNativeEvent.load"));
    for other in ["close=reveal", "message=receive"] {
        let app = source.replace("load=reveal", &format!("load=reveal {other}"));
        let plan = contract::compile(&app).unwrap();
        assert!(admit_plan(&plan, dir.path(), false).is_err());
    }
    for handler in ["currententrychange", "navigatesuccess"] {
        let app = source.replace("load=reveal", &format!("load=reveal {handler}=reveal"));
        let plan = contract::compile(&app).unwrap();
        let errors = admit_plan(&plan, dir.path(), false).unwrap_err();
        let message = &errors[0].message;
        assert!(message.contains(&format!("`{handler}=`")), "{message}");
        assert!(!message.contains("data:text/html"), "{message}");
    }
}

#[test]
fn a_document_reports_its_lost_process_only_to_an_app_that_listens() {
    let source = r#"component App
  state broken = false
  action lost(e: FrameNavigation)
    broken = e.error == "crashed"
  action retry
    reload("chapter")
  action heard(data: string)
    broken = data == ""
  view
    column
      iframe id="chapter" "data:text/html,Hello" sandbox="" LOST height=300
      iframe "data:text/html,Other" sandbox="" height=300
      if broken
        button "Retry" press=retry
"#;
    let dir = std::path::Path::new(".");
    let cfg = MacosAppConfig::defaults_for("reader");
    for (word, listens) in [("navigateerror=lost", true), ("", false)] {
        let plan = contract::compile(&source.replace("LOST", word)).unwrap();
        admit_plan(&plan, dir, false).unwrap();
        for release in [false, true] {
            let (selected, args) =
                exact_macos::build::preview_recipe_args(&plan, &cfg, release).unwrap();
            let (_, swift) = emit_links(&selected);
            assert_eq!(selected.reader_losses.len(), usize::from(listens));
            assert_eq!(swift.contains("    lost: lost,"), listens);
            assert_eq!(swift.contains("\"crashed\""), listens);
            assert_eq!(
                args.iter().any(|a| a.contains("exact_reader_lost")),
                listens
            );
        }
    }
    let scripted = source
        .replace("LOST", "navigateerror=lost message=heard")
        .replacen("sandbox=\"\"", "sandbox=\"allow-scripts\"", 1);
    let errors = admit_plan(&contract::compile(&scripted).unwrap(), dir, false).unwrap_err();
    let message = &errors[0].message;
    assert!(message.contains("remove `navigateerror=`"), "{message}");
}

#[test]
fn a_document_has_covered_edges_only_where_the_app_says_so() {
    let source = r#"component App
  state bar = 80
  action find
    openFind("chapter")
  view
    column
      scroll scroll-padding-bottom=20 height=100
        button "Find" press=find
      iframe id="chapter" "data:text/html,Hello" sandbox="" COVER height=300
"#;
    let cfg = MacosAppConfig::defaults_for("reader");
    for (cover, covered) in [
        ("", false),
        ("scroll-padding-bottom=bar", true),
        ("scroll-padding=8", true),
    ] {
        for find in [true, false] {
            let mut source = source.replace("COVER", cover);
            if !find {
                source = source.replace("openFind(\"chapter\")", "bar = 34");
            }
            let plan = contract::compile(&source).unwrap();
            admit_plan(&plan, std::path::Path::new("."), false).unwrap();
            let (selected, args) =
                exact_macos::build::preview_recipe_args(&plan, &cfg, true).unwrap();
            let (_, swift) = emit_links(&selected);
            assert_eq!(swift.contains("class EdgeReader"), covered, "{cover}");
            assert_eq!(swift.contains(".scrollpolicy"), covered, "{cover}");
            assert_eq!(swift.contains("class FindReader"), find, "{cover}");
            let flag = args.iter().any(|a| a.contains("exact_reader_edges"));
            assert_eq!(flag, covered, "{cover}");
        }
    }
}

#[test]
fn seeded_reader_links_only_report_passive_frame_activations() {
    let dir = tempfile::tempdir().unwrap();
    let source = r#"routes nav
  home "/"
  detail "/detail"
component App
  state last = ""
  action went(e: FrameNavigation)
    last = e.destination
    preventDefault()
  action follow(url: string)
    nav = go(nav, url)
  view
    main navigationKey=`${top(nav).id}`
      iframe src="data:text/html,Hello" sandbox="" navigate=went width="100%"
      iframe src="data:text/html,Other" sandbox=""
      text last
"#;
    let cfg = MacosAppConfig::defaults_for("reader");
    for enabled in [true, false] {
        let binding = if enabled { "navigate=went" } else { "" };
        let plan = contract::compile(&source.replace("navigate=went", binding)).unwrap();
        admit_plan(&plan, dir.path(), false).unwrap();
        for release in [true, false] {
            let (selected, args) =
                exact_macos::build::preview_recipe_args(&plan, &cfg, release).unwrap();
            assert!(selected.router && !selected.nav_chrome);
            let (_, swift) = emit_links(&selected);
            assert_eq!(swift.contains("SceneNativeEvent.navigate"), enabled);
            assert_eq!(swift.contains("ReaderLinkGate"), enabled);
            assert!(!swift.contains("SceneNativeEvent.message"));
            assert!(!selected.open_url);
            if enabled {
                assert!(selected.captured.is_some_and(|c| c.shown));
            }
            assert_eq!(
                args.iter().any(|a| a.contains("exact_reader_links")),
                enabled
            );
        }
    }
    let root = source.replace("main navigationKey", "main navigate=follow navigationKey");
    let both = contract::compile(&root).unwrap();
    assert!(select_for_plan(&both, &cfg, true).nav_chrome);
}

#[test]
fn a_document_links_its_place_only_where_the_app_sets_or_hears_it() {
    let cfg = MacosAppConfig::defaults_for("reader");
    let source = r#"component App
  state place = 0
  action moved(left: number, top: number)
    place = top
  action read(left: number, top: number, e: ScrollEvent)
    place = e.scrollTop
  view
    column
      scroll scrollTop=place scroll=moved height=100
        text `${place}`
      iframe "data:text/html,Hello" sandbox="" PLACE height=300
"#;
    let dir = std::path::Path::new(".");
    for (place, linked, listeners) in [
        ("", false, 0),
        ("scrollTop=place", true, 0),
        ("scroll=moved", true, 1),
        ("scrollTop=place scroll=moved", true, 1),
    ] {
        let plan = contract::compile(&source.replace("PLACE", place)).unwrap();
        admit_plan(&plan, dir, false).unwrap();
        for release in [false, true] {
            let (selected, args) =
                exact_macos::build::preview_recipe_args(&plan, &cfg, release).unwrap();
            let (_, swift) = emit_links(&selected);
            assert_eq!(swift.contains("class ReaderPlace"), linked);
            assert_eq!(selected.reader_scrolls.len(), listeners);
            assert_eq!(
                args.iter().any(|a| a.contains("exact_reader_place")),
                linked
            );
            let event = format!(
                "report: [UInt32]({:?}).contains(doc)",
                selected.reader_scrolls
            );
            assert_eq!(swift.contains(&event), linked, "{place}");
        }
    }
    let plan = contract::compile(&source.replace("PLACE", "scroll=read")).unwrap();
    let errors = admit_plan(&plan, dir, false).unwrap_err();
    assert!(errors[0].message.contains("without a `ScrollEvent`"));
}

#[test]
fn scripted_reader_needs_an_explicit_message_channel_and_a_local_source() {
    let dir = tempfile::tempdir().unwrap();
    let source = r#"component App:
  state note = "Waiting"
  state body = "data:text/html,First"
  action receive(data: string):
    note = data
  action closed:
    note = "Closed"
  view:
    column:
      text note
      iframe src=body sandbox="allow-scripts" message=receive close=closed scroll-padding-top=40
      iframe "data:text/html,Passive" sandbox=""
"#;
    let plan = contract::compile(source).unwrap();
    admit_plan(&plan, dir.path(), false).unwrap();
    let cfg = MacosAppConfig::defaults_for("reader");
    let selected = select_for_plan(&plan, &cfg, true);
    let (_, swift) = emit_links(&selected);
    assert!(selected.native_hints);
    assert!(swift.contains("SceneNativeEvent.message"));
    assert!(swift.contains("SceneNativeEvent.close"));
    assert!(swift.contains("class EdgeReader"));
    assert!(!swift.contains("SceneNativeEvent.load"));
    let (_, passive) = emit_links(&select_for_plan(
        &frame(r#""data:text/html,Passive" sandbox="""#),
        &cfg,
        true,
    ));
    assert!(!passive.contains("SceneNativeEvent.message"));
    for handlers in [
        r#"sandbox="allow-scripts" message=receive"#,
        r#"sandbox="" message=receive"#,
        r#"sandbox="" close=closed"#,
    ] {
        let linked = source.replace(
            r#"sandbox="allow-scripts" message=receive close=closed"#,
            &format!("{handlers} navigate=closed"),
        );
        let errors =
            admit_plan(&contract::compile(&linked).unwrap(), dir.path(), false).unwrap_err();
        let message = &errors[0].message;
        assert!(
            message.contains("`navigate=`") && message.contains("passive"),
            "{message}"
        );
    }
    for other in [
        source.replace("allow-scripts", ""),
        source.replace("allow-scripts", "allow-scripts allow-same-origin"),
        source.replace("src=body", r#""https://example.invalid""#),
        source.replace(" message=receive", ""),
    ] {
        let plan = contract::compile(&other).unwrap();
        assert!(admit_plan(&plan, dir.path(), false).is_err(), "{other}");
    }
}

#[test]
fn seeded_commands_to_a_document_link_only_where_an_action_has_one() {
    let config = MacosAppConfig::defaults_for("reader");
    for (command, used) in [
        (r#"postMessage(data, "note")"#, true),
        (r#"reload("note")"#, true),
        (r#"reload("note", ignoreCache=true)"#, true),
        (r#"openFind("note")"#, true),
        ("last = data", false),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state last = ""
  action hear(data: string):
    {command}
  view:
    column:
      text last
      iframe "data:text/html,Hello" id="note" sandbox="allow-scripts" message=hear
"#
        ))
        .unwrap();
        admit_plan(&plan, std::path::Path::new("."), false).unwrap();
        for release in [false, true] {
            let (selected, args) =
                exact_macos::build::preview_recipe_args(&plan, &config, release).unwrap();
            let (_, swift) = emit_links(&selected);
            assert_eq!(selected.host_commands, used, "{command}");
            let flag = args.iter().any(|a| a.contains("exact_document_commands"));
            assert_eq!(flag, used, "{command}");
            let linked = swift.contains("as? ExactWebViewReader)?.reload()");
            assert_eq!(linked, used, "{command}");
            // Only an app that opens Find carries the reader that searches.
            let searches = swift.contains("class FindReader");
            assert_eq!(searches, command.starts_with("openFind"), "{command}");
        }
    }
}

#[test]
fn seeded_unsupported_frames_are_refused_before_build() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("message.html"), "<p>Hello</p>").unwrap();
    for attrs in [
        r#""https://example.org" sandbox="""#,
        r#""/message.html" sandbox="allow-scripts""#,
        r#""/message.html""#,
        r#""/absent.html" sandbox="""#,
        r#""/message.html" sandbox="" apple.allowsMagnification=true"#,
        r#""/../message.html" sandbox="""#,
        r#""https://example.org" partition="work""#,
    ] {
        let failures = admit_plan(&frame(attrs), dir.path(), false).expect_err(attrs);
        assert!(failures[0].message.contains("iframe"), "{failures:?}");
    }
}

#[cfg(unix)]
#[test]
fn seeded_symlink_cannot_bundle_html_from_outside_the_app() {
    let root = tempfile::tempdir().unwrap();
    let app = root.path().join("app");
    std::fs::create_dir(&app).unwrap();
    std::fs::write(root.path().join("outside.html"), "<p>Outside</p>").unwrap();
    std::os::unix::fs::symlink("../outside.html", app.join("message.html")).unwrap();
    let plan = frame(r#""/message.html" sandbox="""#);
    let errors = admit_plan(&plan, &app, false).unwrap_err();
    assert!(errors[0].message.contains("inside the app"));
}

/// Compile the reader and other sources, one of them with an edit, beside a test program, and
/// run it.
#[cfg(target_os = "macos")]
fn run_reader(program: &str, others: &[&str], (from, to): (&str, &str)) -> bool {
    use std::process::Command;
    let dir = tempfile::tempdir().unwrap();
    let bin = dir.path().join("reader");
    let host = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let mut found = false;
    let pictures = program == "tests/reader/Images.swift";
    let sources: Vec<_> = ["../../modules/packages/webview/swift/ExactWebView.swift"]
        .iter()
        .chain(others)
        .map(|path| {
            let source = std::fs::read_to_string(host.join(path)).unwrap();
            found |= source.contains(from);
            let edited = dir.path().join(host.join(path).file_name().unwrap());
            std::fs::write(&edited, source.replace(from, to)).unwrap();
            edited
        })
        .collect();
    assert!(found, "{from}");
    let compile = |args: &[&str]| {
        let mut command = Command::new("xcrun");
        command
            .current_dir(host)
            .args(["swiftc", "-swift-version", "6"])
            .args(args);
        command
    };
    // An app-owned provider makes ExactModules importable without the package embed stubs.
    let modules = dir.path().join("ExactModules.swiftmodule");
    assert!(compile(&[
        "-emit-module",
        "-module-name",
        "ExactModules",
        "../../modules/apple-runtime/ExactModules.swift",
        "-emit-module-path",
    ])
    .arg(modules)
    .status()
    .unwrap()
    .success());
    let mut command = compile(&[program]);
    if pictures {
        command.args(["-D", "READER_ILLUSTRATIONS"]);
    }
    assert!(command
        .arg("-I")
        .arg(dir.path())
        .args(&sources)
        .arg("-o")
        .arg(&bin)
        .status()
        .unwrap()
        .success());
    let jail = if pictures {
        use exact_pkg_webview::artifact_jail::{READER_IMAGE_POLICY, READER_IMAGE_RULES};
        [READER_IMAGE_POLICY, READER_IMAGE_RULES]
    } else {
        [ARTIFACT_SANDBOX_CSP, IOS_WK_BLOCK_ALL_RULE_LIST_JSON]
    };
    Command::new(bin).args(jail).status().unwrap().success()
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles and runs the WebKit navigation delegates"]
fn seeded_local_policy_is_single_use_and_drops_stale_decisions() {
    let others = ["../../apple/reader/ReaderLinkGate.swift"];
    assert!(run_reader("tests/ReaderPolicy.swift", &others, ("", "")));
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles and follows the links of a document"]
fn seeded_a_link_scrolls_to_its_place_and_loads_nothing() {
    let program = "tests/reader/Links.swift";
    let others = ["../../apple/reader/ReaderLinkGate.swift"];
    assert!(run_reader(program, &others, ("", "")));
    for fault in [
        // A citation after the first note is still a link of this document.
        (
            "rest.isEmpty || rest.first == \"#\" ? rest : nil",
            "rest.isEmpty ? rest : nil",
        ),
        // A link to the empty page itself replaces the document.
        ("fragment(url)?.isEmpty == false", "fragment(url) != nil"),
        (
            "webView.scrollToVisible(NSRect(x: 0, y: top, width: 1, height: page.height))",
            "_ = (top, page)",
        ),
        ("place.removingPercentEncoding", "String(place)"),
    ] {
        assert!(!run_reader(program, &others, fault), "{fault:?}");
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles a reader and ends the processes of its documents"]
fn seeded_a_document_tells_once_that_its_process_ended() {
    let program = "tests/reader/Lost.swift";
    let others = ["../../apple/reader/ReaderLinkGate.swift"];
    assert!(run_reader(program, &others, ("", "")));
    for fault in [
        ("self.lose(resized, lost)", "_ = lost"),
        // The next turn of the app opens the document, or `reload` does nothing.
        ("(current, self.again) = (key, again)", "_ = (key, again)"),
        ("(current, self.again) = (key, again)", "current = key"),
        ("lost: lost, receive: receive", "receive: receive"),
        // A new width drops a report that a busy app has not taken.
        ("guard gate != nil || refusal != nil else { return }", ""),
        ("deliver(lost)", "_ = lost()"),
        ("else { refuse(resized) }", ""),
    ] {
        assert!(!run_reader(program, &others, fault), "{fault:?}");
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles a reader and covers the edges of its document"]
fn seeded_the_end_of_a_document_clears_a_bar_over_it() {
    let program = "tests/reader/Covers.swift";
    let others = ["swift/ReaderEdges.swift", "swift/ReaderFind.swift"];
    assert!(run_reader(program, &others, ("", "")));
    // The path of an earlier system, on this one.
    assert!(run_reader(program, &others, ("macOS 26.0", "macOS 99.0")));
    for fault in [
        // The safe area counts twice, or the bar hides it.
        (
            "max(safe.bottom, covered.bottom)",
            "safe.bottom + covered.bottom",
        ),
        ("max(safe.bottom, covered.bottom)", "covered.bottom"),
        // The bar changes and the document does not hear of it.
        ("oldValue) { needsLayout = true }", "oldValue) {}"),
    ] {
        assert!(!run_reader(program, &others, fault), "{fault:?}");
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles and runs documents that hear the app"]
fn seeded_a_document_hears_the_app_in_order_from_its_start() {
    let program = "tests/ReaderPosts.swift";
    assert!(run_reader(program, &[], ("", "")));
    for fault in [
        // What an action posts to the document that it opens is lost.
        ("listens || posts.count < 64", "listens"),
        ("reply(posts, nil)", "reply(Array(posts.reversed()), nil)"),
        ("func reload() { again?() }", "func reload() {}"),
        ("resized: resized, loaded: loaded,", "resized: resized,"),
        // A document in a hidden window hears nothing.
        ("Policy = .throttle", "Policy = .suspend"),
        // `close()` in a document with a history does nothing, or it overtakes a text, or it
        // meets a name of the document.
        ("window.close = ", ""),
        ("later(send, 0, event)", "send(event)"),
        (
            "later(send, 0, event)",
            "later(() => send(new Event('exactclose')))",
        ),
    ] {
        assert!(!run_reader(program, &[], fault), "{fault:?}");
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles and runs the Find bar over a document"]
fn seeded_find_in_a_document_goes_through_its_matches_and_stays() {
    let program = "tests/reader/Find.swift";
    let others = ["swift/ReaderFind.swift"];
    assert!(run_reader(program, &others, ("", "")));
    for fault in [
        // A bar over text of the document, and one that opens before the document has loaded.
        ("frame.size.height -= safeAreaInsets.top + header", ""),
        ("while self?.isLoading == true", "while false"),
        // Text that does not show, text across blocks, and text that the markup splits.
        (r#"if (style.display === "none" || "#, "if ("),
        (r#"if (apart) text += "\\n";"#, ""),
        (r#"gap[0] > " " ? "" : " ""#, "gap"),
        (r#" ? 1 : 0"#, " ? 0 : 0"),
        // The document stays where it was, or loses the match when the bar opens again.
        ("scrollBy({", "void ({"),
        ("content.scrollToVisible(", "_ = ("),
        ("show(selection)\n", "\n"),
        ("finder = NSTextFinder()\n    text", "text"),
        // A key belongs to the view with the focus.
        ("focus.isDescendant(of: self)", "true"),
        ("next ? .nextMatch : .previousMatch", ".nextMatch"),
    ] {
        assert!(!run_reader(program, &others, fault), "{fault:?}");
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles and runs documents that open at a place"]
fn seeded_a_document_opens_at_its_place_and_reports_the_next() {
    let program = "tests/reader/Place.swift";
    let others = ["../../apple/reader/ReaderPlace.swift"];
    assert!(run_reader(program, &others, ("", "")));
    for fault in [
        // The start moves a person who has scrolled, glides, or comes back as a report.
        ("if (!scrollX && !scrollY) scrollTo", "scrollTo"),
        ("\"instant\"", "\"auto\""),
        ("known = `${left} ${top}`", "known = \"\""),
        // It comes again with the next layout.
        ("guard !begun, ", "guard "),
        // A document that has gone reports, and a busy app misses the last place.
        ("web === reader?.content", "true"),
        (
            "guard !report(place) else { return }",
            "if true || report(place) { return }",
        ),
    ] {
        assert!(!run_reader(program, &others, fault), "{fault:?}");
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles and runs a document that looks for the network"]
fn seeded_a_document_with_scripts_reaches_no_network() {
    let program = "tests/ReaderNetwork.swift";
    let shared = ["tests/NetworkRoads.swift"];
    assert!(run_reader(program, &shared, ("", "")));
    for fault in [
        ("delete window.RTCPeerConnection", ""),
        // A child frame whose own load is refused keeps the constructor.
        ("sandbox allow-scripts; ", ""),
        ("config.userContentController.add(list)", ""),
        ("\"exact:document\"", "\"about:blank\""),
    ] {
        assert!(!run_reader(program, &shared, fault), "{fault:?}");
    }
}

#[test]
fn seeded_reader_cannot_load_a_document_from_another_plan_generation() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("message.html"), "<p>Initial</p>").unwrap();
    std::fs::write(dir.path().join("delivery.json"), "{}").unwrap();
    let errors =
        admit_plan(&frame(r#""/message.html" sandbox="""#), dir.path(), false).unwrap_err();
    assert!(errors[0].message.contains("delivery.json"));
}

#[test]
fn seeded_reactive_reader_admits_data_but_never_grants_navigation() {
    let dir = tempfile::tempdir().unwrap();
    let app = r#"component App:
  state message = "data:text/html,%3Cp%3EHello%3C%2Fp%3E"
  view:
    iframe src=message sandbox="" width=480 testId="message"
"#;
    let plan = contract::compile(app).unwrap();
    admit_plan(&plan, dir.path(), false).unwrap();
    let inline = frame(r#""data:text/html;charset=UTF-8;base64,SGVsbG8=" sandbox="""#);
    admit_plan(&inline, dir.path(), false).unwrap();
    for bad in [
        r#"sandbox="""#,
        r#""data:text/plain,Hello" sandbox="""#,
        r#""data:text/html,Hello" sandbox="allow-scripts""#,
    ] {
        assert!(admit_plan(&frame(bad), dir.path(), false).is_err(), "{bad}");
    }
    let unsafe_plan =
        contract::compile(&app.replace("sandbox=\"\"", "sandbox=\"allow-scripts\"")).unwrap();
    assert!(admit_plan(&unsafe_plan, dir.path(), false).is_err());
}

#[test]
fn a_reader_binds_only_a_local_image_operation() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let package = root.join("modules/library");
    std::fs::create_dir_all(package.join("macos")).unwrap();
    std::fs::write(package.join("macos/Library.swift"), "import Foundation").unwrap();
    std::fs::write(
        root.join("app.json"),
        r#"{"app":{"name":"Book","id":"example.book"},"packages":["local/library"]}"#,
    )
    .unwrap();
    let declaration = "type Illustration = { type: string, body: bytes }\nmodule:\n  async illustration(volume: string, entry: string) -> Illustration\n";
    let app = r#"use illustration from "local/library"
component App:
  state book = "a"
  view:
    iframe "data:text/html,Book" sandbox="" fetch=illustration(book)
"#;
    let compile = |source: &str, module: &str| {
        std::fs::write(package.join("module.contract"), module).unwrap();
        let path = root.join("app.contract");
        std::fs::write(&path, source).unwrap();
        contract::compile_path(&path)
    };
    let plan = compile(app, declaration).unwrap();
    let links = |p: &exact_plan::Plan| {
        emit_links(&select_for_plan(
            p,
            &MacosAppConfig::defaults_for("Book"),
            true,
        ))
        .1
    };
    let linked = links(&plan);
    assert!(linked.contains("local/library.illustration") && linked.contains("entry"));
    assert!(linked.contains("WKURLSchemeHandler"));
    let plain = links(&frame(r#""data:text/html,Book" sandbox="""#));
    assert!(!plain.contains("exact-reader") && !plain.contains("WKURLSchemeHandler"));
    for platform in ["web", "android", "linux", "windows", "ios"] {
        let host = Some(platform);
        let errors = contract::CompileSession::for_target(host)
            .check_target(&root.join("app.contract"), host, &mut Default::default())
            .err()
            .unwrap();
        assert!(
            errors.iter().any(|e| e
                .message
                .contains("Put the pictures into the page as data: addresses on this host.")),
            "{platform}: {errors:?}"
        );
    }
    let alias = app
        .replace("illustration from", "illustration as picture from")
        .replace("illustration(book)", "picture(book)");
    assert!(links(&compile(&alias, declaration).unwrap()).contains("local/library.illustration"));
    let mut config = MacosAppConfig::defaults_for("Book");
    config.prewarm_reader = true;
    let mixed = app.replace(
        "    iframe",
        "    column:\n      iframe \"data:text/html,Cover\" sandbox=\"\"\n      iframe",
    );
    let mixed = compile(&mixed, declaration).unwrap();
    for release in [false, true] {
        for (p, warm) in [(&plan, false), (&mixed, true)] {
            let selected = select_for_plan(p, &config, release);
            assert_eq!(
                emit_links(&selected)
                    .1
                    .contains("class ExactWebViewPreparation"),
                warm
            );
        }
    }
    let needs_file = declaration.replace("module:", "module:\n  requires fs.read");
    std::fs::write(package.join("module.contract"), needs_file).unwrap();
    std::fs::write(root.join("app.contract"), &alias).unwrap();
    let errors = contract::preflight(root, Some("macos")).unwrap_err();
    assert!(
        errors
            .iter()
            .any(|e| e.code == "manifest-grant-missing" && e.remedy.contains("fs.read app:/tmp")),
        "{errors:?}"
    );
    let send = app
        .replace("illustration from", "illustration, Illustration from")
        .replace(
            "  view:",
            r#"  mutation copy as shape Illustration
  action read:
    send copy = illustration(volume=book, entry="secret.png")
  view:"#,
        );
    assert_eq!(
        compile(&send, declaration).unwrap_err().id,
        "contract-module-bytes"
    );
    for bad in [
        "illustration()",
        "illustration(1)",
        "illustration(book, book)",
        "book",
    ] {
        assert!(
            compile(&app.replace("illustration(book)", bad), declaration).is_err(),
            "{bad}"
        );
    }
    for bad in [
        declaration.replace("async", "read"),
        declaration.replace("async", "present"),
        declaration.replace("body: bytes", "body: string"),
        declaration.replace("entry: string", "entry: number"),
    ] {
        assert!(compile(app, &bad).is_err(), "{bad}");
    }
    let scripts = app.replace("sandbox=\"\"", "sandbox=\"allow-scripts\"");
    assert!(
        admit_plan(&compile(&scripts, declaration).unwrap(), root, false)
            .unwrap_err()
            .iter()
            .any(|e| e.message.contains("fetch"))
    );
    // An app that reads the bytes in TypeScript carries nothing for a reader.
    let script = root.join("app.ts");
    std::fs::write(&script, "import {illustration} from 'local/library';").unwrap();
    let called = compile("component App:\n  view:\n    text \"Book\"\n", declaration).unwrap();
    assert_eq!(called.modules.len(), 1);
    let substitute = called.str(called.modules[0].substitute);
    assert!(!substitute.contains("readerArguments"), "{substitute}");
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compiles and runs the WebKit image provider"]
fn a_reader_fetches_only_visible_images_and_drops_cancelled_reads() {
    let others = [
        "../../apple/reader/ReaderLinkGate.swift",
        "../../modules/packages/webview/swift/reader/ReaderImages.swift",
    ];
    let program = "tests/reader/Images.swift";
    assert!(run_reader(program, &others, ("", "")));
    for fault in [
        ("read(String(path))", "read(\"map.png\")"),
        (
            "head + body, baseURL: gate.images?.base",
            r#"head + body.replacingOccurrences(of: "lazy", with: "eager"), baseURL: gate.images?.base"#,
        ),
        ("\"image/heic\"", "\"image/heic\", \"text/html\""),
        ("running[ObjectIdentifier(task)]?.cancel()", ""),
        ("try Task.checkCancellation()", ""),
    ] {
        assert!(!run_reader(program, &others, fault), "{fault:?}");
    }
}
