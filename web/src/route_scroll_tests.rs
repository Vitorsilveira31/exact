//! Which scroll boxes a route session saves and places.
use crate::{plan, projection, regressions_tests::fixture, route_scroll};

#[test]
fn scroll_restoration_manual_opts_out_of_scroll_kinds() {
    let source = r#"component App
  view
    column
      scroll height=120 testId="default"
        text "Default"
      scroll height=120 scroll-restoration="auto" testId="auto"
        text "Auto"
      scroll height=120 scroll-restoration="manual" testId="manual"
        text "Manual"
      box overflow-x="auto" scroll-restoration="manual" testId="manual-box"
        text "Carousel"
"#;
    let compiled = contract::compile(source).unwrap();
    let plan = plan::Plan::new(&compiled);
    let ids: Vec<_> = route_scroll::scroll_kinds(&plan)
        .into_iter()
        .map(|i| projection::props::literal(&plan, i, exact_kernel_style::PropId::TestId).unwrap())
        .collect();
    assert_eq!(ids, ["default", "auto"]);
}

#[test]
fn scroll_restoration_takes_one_of_two_words() {
    for (word, admitted) in [
        ("\"auto\"", true),
        ("\"manual\"", true),
        ("\"none\"", false),
        ("(own ? \"manual\" : \"auto\")", false),
        ("mode", false),
    ] {
        let mode = if word == "mode" {
            "  derive mode = \"manual\"\n"
        } else {
            ""
        };
        let source = format!(
            "component App:\n  state own = true\n{mode}  action flip:\n    own = !own\n  view:\n    column:\n      button \"Flip\" press=flip\n      scroll height=100 scroll-restoration={word}:\n        text `${{own}}`\n      if own:\n        scroll height=100 scrollTop=(own ? 9 : 0) scroll-restoration={word}:\n          text \"Shown\"\n"
        );
        for development in [false, true] {
            let (_temp, mut request) = fixture(&source);
            request.development = development;
            match crate::prepare(&request) {
                Ok(site) => {
                    let page = String::from_utf8_lossy(&site.files["index.html"]);
                    assert!(admitted && !page.contains("...{}"), "{word}: {page}");
                }
                Err(e) => assert!(
                    !admitted && format!("{e:?}").contains("scroll-restoration is"),
                    "{word}: {e:?}"
                ),
            }
        }
    }
}

#[test]
fn a_page_notes_what_its_scroll_commands_move() {
    for (command, scrolls) in [
        ("scrollIntoView(\"field\", block=\"start\")", true),
        ("scrollBy(\"box\", 0, 90)", true),
        ("focus(\"field\")", true),
        ("selectText(\"field\")", true),
        ("blur()", false),
    ] {
        for (body, boxes) in [
            ("column id=\"box\" height=120 overflow-y=\"auto\"", true),
            ("column", false),
        ] {
            if !boxes && command.starts_with("scrollBy") {
                continue;
            }
            let source = format!(
                r#"routes nav
  home "/"
    render=build
  far "/far"
    render=build
component App
  state note = ""
  action write(next: string)
    note = next
  action open
    nav = push(nav, path("far"))
    {command}
  view
    main navigationKey=`${{top(nav).id}}`
      button "Open" press=open
      {body}
        input id="field" aria-label="Note" value=note input=write
"#
            );
            for development in [false, true] {
                let (_temp, mut request) = fixture(&source);
                request.development = development;
                let site = crate::prepare(&request).unwrap();
                let noted = site.files.iter().any(|(name, file)| {
                    (name.ends_with(".html") || name.ends_with(".js"))
                        && String::from_utf8_lossy(file).contains("_kept")
                });
                assert_eq!(noted, scrolls && boxes, "{command}, {body}");
            }
        }
    }
}

/// Only an app that moves the focus itself pays for the claim, in the router and in its sheets.
#[test]
fn a_focus_command_alone_adds_the_focus_claim() {
    let publish = |command: &str, development| {
        let source = format!(
            r#"routes nav:
  home "/":
    picker "/picker" modal
component App:
  state note = ""
  action leave:
    nav = back(nav)
    {command}
  view:
    main navigationKey=`${{top(nav).id}}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}`:
          input id="field" aria-label="Note" bind=note
          link "Open" href="/picker"
          button "Leave" press=leave
"#
        );
        let (_temp, mut request) = fixture(&source);
        request.development = development;
        let site = crate::prepare(&request).unwrap();
        let files = site.files.into_iter();
        files
            .map(|(_, file)| String::from_utf8_lossy(&file).into_owned())
            .collect::<String>()
    };
    for development in [false, true] {
        for command in [r#"focus("field")"#, r#"selectText("field")"#] {
            let site = publish(command, development);
            assert!(site.contains("._claim=true"), "{command}");
            assert!(site.contains("node.contains(held)"), "{command}");
        }
        let site = publish(r#"note = "left""#, development);
        assert!(site.contains("node.showModal()"));
        assert!(!site.contains("_claim"));
    }
}

#[test]
fn route_scroll_skips_window_reset_when_document_scroller_is_inert() {
    let source = r#"routes nav:
  home "/"
  detail "/detail"
component App:
  view:
    column:
      scroll document height=120 inert=(top(nav).name == "detail"):
        text "Feed"
"#;
    let compiled = contract::compile(source).unwrap();
    let plan = plan::Plan::new(&compiled);
    let kinds = route_scroll::scroll_kinds(&plan);
    let emitted =
        route_scroll::scroll_session(&plan, &kinds, false, true, false, false, (false, false))
            .unwrap();
    assert!(
        emitted.contains(
            "still=routePagesLeft?.has(page)&&page.closest('[inert]')&&nav.stack.some(([id])=>id===routePageVisit);\nif(saved||!restore&&!still)place(window,"
        ),
        "expected inert document-scroller guard before place(window, left, top)"
    );
}

#[test]
fn a_session_reveals_a_part_only_when_the_view_can_name_one() {
    for (attribute, reveals) in [
        ("", false),
        (" testId=\"last\"", false),
        (" id=\"last\"", true),
    ] {
        let source = format!(
            r#"routes nav:
  home "/"
component App:
  view:
    scroll height=120:
      text "Feed"
      text "End"{attribute}
"#
        );
        let compiled = contract::compile(&source).unwrap();
        let plan = plan::Plan::new(&compiled);
        let kinds = route_scroll::scroll_kinds(&plan);
        let emitted =
            route_scroll::scroll_session(&plan, &kinds, false, true, false, false, (false, false))
                .unwrap();
        assert_eq!(emitted.contains("scrollIntoView"), reveals, "{attribute}");
    }
}

#[test]
fn scroll_document_emits_attribute_and_targets_scrolling_element() {
    let src = r#"routes nav
  home "/" render=build
  detail "/detail" render=build
  notfound render=build
component App
  state offset = 120
  derive cur = top(nav)
  action follow(u: string)
    nav = go(nav, u)
  action jump
    offset = 360
  view
    column navigationKey=`${cur.id}` navigate=follow
      if cur.name == "home"
        scroll document height=400 scrollTop=offset
          button press=jump
            text "Jump"
          link href=path("detail")
            text "Detail"
      else
        scroll document height=400 scrollTop=offset
          text "Detail"
"#;
    let (_dir, request) = crate::regressions_tests::fixture(src);
    let built = crate::prepare(&request).unwrap();
    let html = std::str::from_utf8(built.files.get("index.html").unwrap()).unwrap();
    assert!(
        html.contains("data-exact-scroll-document"),
        "scroll document=true must emit data-exact-scroll-document"
    );
    assert!(
        html.contains("scrollOffsets(node,row.attrs,true);"),
        "SSR adoption must pass adopting=true to scrollOffsets"
    );
    assert!(
        html.contains("port=page?document.scrollingElement:node"),
        "scrollOffsets must move the window for the page"
    );
    assert!(
        html.contains(
            "place(window,page?._offsets?.scrollLeft??left,page?._offsets?.scrollTop??top)"
        ),
        "a forward move must open the page at its bound offsets"
    );
}

/// Calls that share a body give one node several boxes. The session has to tell them apart, and
/// leave out the box of a closed dialog, as it does when each call has a node of its own.
#[test]
fn a_session_counts_the_boxes_of_a_shared_body() {
    let feed = |name: &str| {
        format!(
            "component {name}(id: string):\n  view:\n    list testId=id height=90:\n      text id\n"
        )
    };
    let session = |calls: &str, bodies: &str, shared: usize| {
        let source = format!(
            r#"routes nav:
  home "/"
component App:
  view:
    column navigationKey=`${{top(nav).id}}`:
{calls}{bodies}"#
        );
        let compiled = contract::compile(&source).unwrap();
        assert_eq!(compiled.component_uses.len(), shared, "{source}");
        let plan = plan::Plan::new(&compiled);
        let kinds = route_scroll::scroll_kinds(&plan);
        route_scroll::scroll_session(&plan, &kinds, false, true, false, false, (false, false))
            .unwrap()
    };
    let beside = "      One(id=\"a\")\n      Two(id=\"b\")\n";
    let dialog =
        "      One(id=\"a\")\n      dialog id=\"d\" aria-label=\"D\":\n        Two(id=\"b\")\n";
    let rows = "      for id in [\"a\", \"b\"] key=id:\n        One(id=id)\n      column:\n        Two(id=\"c\")\n";
    for (calls, overlay, repeated) in [
        (beside, false, false),
        (dialog, true, false),
        (rows, false, true),
    ] {
        let apart = session(calls, &(feed("One") + &feed("Two")), 0);
        let one = calls.replace("Two(", "One(");
        for session in [session(&one, &feed("One"), 2), apart] {
            assert!(session.contains("movedPanes"), "{calls}");
            assert_eq!(
                session.contains("closest('dialog,[popover]')"),
                overlay,
                "{calls}"
            );
            assert_eq!(
                session.contains("index=saved&&new Map()"),
                repeated,
                "{calls}"
            );
        }
    }
    // Each `Shell` draws the children of its own call, so this page has one list.
    let shell = "component Shell:\n  slot\n  view:\n    column padding=4:\n      children\n";
    let children = "      Shell():\n        list height=90:\n          text \"a\"\n      Shell():\n        text \"b\"\n";
    assert!(!session(children, shell, 2).contains("movedPanes"));
    // A `Shell` that draws its children in a `for` gives the one node of the list several boxes.
    let rows = "component Shell:\n  slot\n  view:\n    column padding=4:\n      for i in range(2) key=i:\n        children\n";
    let dialog = children.replace("\n      ", "\n        ").replacen(
        "      Shell",
        "      dialog id=\"d\" aria-label=\"D\":\n        Shell",
        1,
    );
    for calls in [children, dialog.as_str()] {
        let session = session(calls, rows, 2);
        assert!(session.contains("movedPanes"), "{calls}");
        assert!(session.contains("index=saved&&new Map()"), "{calls}");
    }
}

#[test]
fn many_scroll_boxes_share_key_prefix_tests() {
    let boxes = "      scroll height=80\n        text \"Options\"\n".repeat(80);
    let source = format!("component App\n  view\n    column\n{boxes}");
    let compiled = contract::compile(&source).unwrap();
    let plan = plan::Plan::new(&compiled);
    let sites = route_scroll::scroll_kinds(&plan);
    let selector = route_scroll::scroll_selector(&plan, &sites, false);
    assert!(selector.contains("[data-k^=n1]:is("));
    for site in sites {
        let term = route_scroll::scroll_selector(&plan, &[site], false);
        assert!(selector.contains(&term), "{term}");
    }
}
