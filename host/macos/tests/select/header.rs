//! What a window header links: its controls, toolbar and subtitle.
use super::*;

#[test]
fn macos_header_controls_link_the_toolbar_once_the_engine_hides_the_header() {
    let config = MacosAppConfig::defaults_for("Study");
    let select = |page: &str| {
        let page = page.replace('\n', "\n    ");
        let source = format!(
            r#"routes nav:
  home "/"
component App:
  state n = 0
  state q = ""
  action go:
    n = 1
  action find(v: string):
    q = v
  view:
    {page}
component Add(add: action()):
  view:
    button "Add" press=add
component Title(tap: action()):
  view:
    button press=tap:
      h1 "A"
component Tab(add: action()):
  view:
    button "One" role="tab" press=add
"#
        );
        let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{e:?}\n{source}"));
        select_for_plan(&plan, &config, true)
    };
    let check = |page: &str, linked: bool| {
        let selected = select(page);
        let toolbar = emit_links(&selected).1.contains("func installMacToolbar(");
        assert_eq!((selected.nav_chrome, toolbar), (linked, linked), "{page}");
        selected
    };
    let page = |header: &str| {
        let header = header.replace('\n', "\n    ");
        format!(
            r#"column navigationKey="1":
  header:
    {header}
  text "Body" title="Tip""#
        )
    };
    for header in [
        "h1 \"A\"\nbutton \"Add\" press=go",
        "h1 \"A\"\nif n > 0:\n  button \"Add\" press=go",
        "h1 \"A\"\nAdd(add=go)",
        "link \"Next\" href=\"/\"\nh1 \"A\"",
        "h1 \"A\"\nrow href=`/${n}`:\n  text \"b\"",
        "h1 \"A\"\nbutton \"Add\" disabled=true",
        "h1 \"A\"\nbutton \"Add\" popovertarget=(n > 0 ? \"a\" : \"b\")",
        "h1 \"A\"\nbutton \"Add\" command=\"show-modal\" commandfor=(n > 0 ? \"a\" : \"b\")",
        // Without its heading, a pressable title is a button.
        "button press=go:\n  if n > 0:\n    h1 \"A\"\n  else:\n    text \"Set a name\"",
        "button press=go:\n  h1 \"A\" display=(n > 0 ? \"flex\" : \"none\")\n  text \"b\"",
        "button press=go:\n  row role=\"heading\":\n    text \"b\"",
        "button popovertarget=\"menu\":\n  h1 \"A\"",
        // The engine skips a heading in a popover, and only the first title is not a button.
        "button press=go:\n  text \"b\"\n  column popover=\"auto\" id=\"menu\":\n    h1 \"A\"",
        "button press=go:\n  h1 \"A\"\nbutton press=go:\n  h1 \"B\"",
        // One title in the source can stand in the header twice.
        "for i in range(2) key=i:\n  button press=go:\n    h1 \"A\"",
        "Title(tap=go)\nTitle(tap=go)",
        "h1 \"A\"\nbutton \"Add\" press=go display=(n > 0 ? \"flex\" : \"none\")",
    ] {
        check(&page(header), true);
    }
    for (header, segments) in [
        (
            "h1 \"A\"\nrow role=\"tablist\":\n  button \"One\" role=\"tab\" press=go",
            true,
        ),
        (
            "h1 \"A\"\nrow role=(n > 0 ? \"tablist\" : \"list\"):\n  Tab(add=go)",
            true,
        ),
        ("h1 \"A\"\nbutton \"Add\" press=go", false),
    ] {
        let selected = check(&page(header), true);
        assert_eq!(selected.archive_plan.title_segments, segments);
        assert_eq!(
            emit_links(&selected).1.contains("class MacTitleSegments"),
            segments
        );
    }
    let button = page("h1 \"A\"\nbutton \"Add\" press=go");
    let titles = page("for i in range(2) key=i:\n  button press=go:\n    h1 \"A\"");
    let hidden = |page: &str| page.replace("  header:", "  header display=\"none\":");
    for header in [
        "h1 \"A\"\ntext \"b\"",
        "h1 \"A\"\ntext \"b\" role=\"status\"",
        "button press=go:\n  h1 \"A\"",
        "h1 \"A\"\ncolumn popover=\"auto\" id=\"menu\":\n  button \"Add\" press=go",
        "h1 \"A\"\ncolumn popover=\"auto\" id=\"menu\":\n  Add(add=go)",
        "h1 \"A\"\nbutton \"Add\" press=go display=\"none\"",
        "h1 \"A\"\nrow display=\"none\":\n  button \"Add\" press=go",
    ] {
        check(&page(header), false);
    }
    for page in [
        // The minimal engine leaves the header in the page.
        button.replace(" title=\"Tip\"", ""),
        button.replace(" navigationKey=\"1\"", ""),
        button.replace("  header:", "  text \"Above\"\n  header:"),
        hidden(&button),
        hidden(&titles),
    ] {
        check(&page, false);
    }
    let field = r#"input type="search" value=q input=find aria-label="Find""#;
    let search = page(&format!("h1 \"A\"\n{field}"));
    let selected = check(&search, true);
    assert!(selected.header_search && !selected.search_menu);
    let recent = r#"button "Clear" -exact-menu="separator search" press=go"#;
    let recent = page(&format!("h1 \"A\"\n{field}\n{recent}"));
    let selected = check(&recent, true);
    assert!(selected.search_menu && !selected.status_items && !selected.dock);
    check(&search.replace(" navigationKey=\"1\"", ""), false);
    check(
        &search.replace("value=q", "value=q display=\"none\""),
        false,
    );
}

#[test]
fn macos_window_subtitle_links_only_for_a_header_with_its_own_text() {
    let config = MacosAppConfig::defaults_for("Study");
    let select = |source: &str| {
        let plan = contract::compile(source).unwrap();
        select_for_plan(&plan, &config, true)
    };
    let linked = |source: &str| emit_links(&select(source)).1.contains("window.subtitle =");
    assert!(linked(include_str!("../subtitle/app.contract")));
    let plain = include_str!("../subtitle/plain/app.contract");
    assert!(linked(plain));
    let selected = select(plain);
    assert!(!selected.scene_admission && !selected.nav_chrome);

    // The list section and the router's Not Found page have a header too.
    let page = |header: &str| {
        let header = header.replace('\n', "\n          ");
        format!(
            "routes nav:\n  home \"/\"\ncomponent App:\n  state n = 0\n  action go:\n    n = 1\n  view:\n    main navigationKey=\"1\":\n      column navigationKey=\"1\" navigationBar=\"auto\":\n        header:\n          {header}\n        section:\n          header:\n            text \"Results\"\n"
        )
    };
    // The minimal engine leaves this header and its button in the page. The subtitle must not
    // select the engine that hides them.
    let inline = "h1 \"A\"\ntext \"b\"\nbutton \"Add\" press=go";
    let inline = page(inline).replace(" navigationBar=\"auto\"", "");
    assert!(!linked(&inline) && !select(&inline).native_hints);
    for (header, shown) in [
        ("h1 \"A\"\ntext \"b\"", true),
        ("h1 \"A\"\nrow role=\"group\":\n  text \"b\"", true),
        (
            "h1 \"A\"\ntext \"b\" role=(n > 0 ? \"status\" : \"\")",
            true,
        ),
        ("h1 \"A\"\ntext \"b\" role=\" \"", true),
        ("h1 \"A\"\nif n > 0:\n  text \"b\"", true),
        ("if n > 0:\n  h1 \"A\"\nelse:\n  h1 \"B\"\ntext \"c\"", true),
        ("button press=go:\n  h1 \"A\"\n  text \"b\"", true),
        ("h1 \"A\"", false),
        ("h1 \"A\"\ntext \"b\" role=\"status\"", false),
        ("h1 \"A\"\nrow role=\"status\":\n  text \"b\"", false),
        ("h1 \"A\"\nbutton \"b\" press=go", false),
        ("h1 \"A\"\nbutton press=go:\n  row:\n    text \"b\"", false),
        (
            "h1 \"A\"\nbutton press=go:\n  if n > 0:\n    text \"b\"",
            false,
        ),
        ("h1 \"A\"\nrow href=\"/\":\n  text \"b\"", false),
    ] {
        assert_eq!(linked(&page(header)), shown, "{header}");
    }
}
