use super::*;

#[path = "admission_tests/commands.rs"]
mod commands;
#[path = "admission_tests/scan.rs"]
mod scan;
use exact_plan::asm::Asm;
use exact_plan::builder::PlanBuilder;
use exact_plan::{BindingKind, BindingsId, BindingsRow, EventKind, NodesId, TypeKind};
use exact_schema::{NodeType, PropId, StyleId};

#[test]
fn the_uikit_viewport_follows_the_presenter_even_with_shared_web_metrics() {
    let web = Some(StyleColumn::Web);
    let ios = Some(StyleColumn::Ios);
    assert!(AdmissionHost::UIKit.uikit_viewport(web));
    assert!(AdmissionHost::Portable.uikit_viewport(ios));
    assert!(!AdmissionHost::Portable.uikit_viewport(web));
    assert!(!AdmissionHost::AppKit.uikit_viewport(ios));
}

#[test]
fn routed_grabbers_are_portable_and_require_closed_values() {
    let source = r#"routes nav:
  home "/":
    detail "/detail" modal-on-compact
component App:
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationGrabber="hidden":
          text "Content"
"#;
    let plan = contract::compile(source).unwrap();
    let missing = |host, plan: &Plan| DYNAMIC.admit_on(host, plan, |_, _| {}).unwrap().missing;
    let key = "prop.navigationGrabber";
    for host in [
        AdmissionHost::UIKit,
        AdmissionHost::AppKit,
        AdmissionHost::AndroidCanvas,
        AdmissionHost::Gtk,
        AdmissionHost::Portable,
    ] {
        assert!(!missing(host, &plan).contains_key(key));
    }
    let mut seeded = plan.clone();
    let index = plan.strings.iter().position(|s| s == "hidden").unwrap();
    seeded.strings.set(index, "shown");
    assert_eq!(
        missing(AdmissionHost::UIKit, &seeded).get("value.prop.navigationGrabber"),
        Some(&1)
    );
}

#[test]
fn a_page_chooses_only_among_the_stops_of_its_sheet_routes() {
    let source = |guard: &str, detent: &str| {
        format!(
            r#"routes nav:
  reader "/":
    lookup "/lookup" modal detents="120 medium large" undimmed="120"
    notes "/notes" modal detents="300 large"
    plain "/plain" modal
component App:
  state editing = false
  state stops = "medium"
  action pick(value: string):
    stops = value
  view:
    main navigationKey=`${{top(nav).id}}` navigationBack="back":
      for e in stack(nav) key=e.id:
        if {guard}:
          column navigationKey=`${{e.id}}` {detent}:
            button "Pick" press=pick(e.name)
"#
        )
    };
    let gap = |host, guard: &str, detent: &str| {
        let plan = contract::compile(&source(guard, detent)).unwrap();
        let missing = DYNAMIC.admit_on(host, &plan, |_, _| {}).unwrap().missing;
        missing
            .into_keys()
            .find(|key| key.contains("navigationDetent"))
    };
    let choice = |a: &str, b: &str| format!(r#"navigationDetent=(editing ? "{a}" : "{b}")"#);
    let lookup = r#"e.name == "lookup""#;
    let shared = r#"e.name != "reader""#;
    let either = r#"e.name == "lookup" || e.name == "notes""#;
    let ios = |guard: &str, detent: &str| gap(AdmissionHost::UIKit, guard, detent);
    let (absent, stops) = (
        Some("prop.navigationDetent".into()),
        Some("value.prop.navigationDetent-stops".into()),
    );
    let whole = choice("medium large", "120 medium large");
    assert_eq!(ios(lookup, &whole), None);
    assert_eq!(ios(lookup, &choice("large medium", "120")), None);
    assert_eq!(ios(either, &choice("300", "120 medium")), None);
    for wrong in ["medium full", "90 medium", "300", "", "medium medium"] {
        let detent = choice(wrong, "120 medium large");
        assert_eq!(ios(lookup, &detent), stops, "{wrong}");
    }
    assert_eq!(ios(lookup, "navigationDetent=stops"), stops);
    // The branch names a route without stops, or one that is no sheet.
    for route in ["plain", "reader"] {
        assert_eq!(ios(&format!("e.name == \"{route}\""), &whole), absent);
    }
    // A page that asks for the sheet itself keeps its literal list there.
    let own = r#"navigationPresentation="modal" navigationDetent="200 large""#;
    assert_eq!(ios(r#"e.name == "plain""#, own), None);
    assert_eq!(ios(shared, own), None);
    assert_eq!(ios(shared, &whole), absent);
    assert_eq!(ios(either, own), stops);
    for guard in [
        format!("{lookup} && editing"),
        format!("editing && {lookup}"),
    ] {
        assert_eq!(ios(&guard, &whole), None);
        assert_eq!(ios(&guard, &choice("300", "120")), stops);
    }
    assert_eq!(ios(lookup, own), stops);
    use AdmissionHost::*;
    for host in [AppKit, Gtk] {
        assert_eq!(gap(host, lookup, &whole), absent);
    }
    assert_eq!(gap(AndroidCanvas, lookup, &whole), None);
    assert_eq!(gap(AndroidCanvas, lookup, &choice("90", "120")), stops);
    // Android has no heights of a page's own.
    assert_eq!(gap(AndroidCanvas, shared, own), absent);
    let many: Vec<_> = (1..=33).map(|n| n.to_string()).collect();
    let long = source(lookup, &whole).replace(
        "120 medium large\" undimmed",
        &format!("120 medium large {}\" undimmed", many.join(" ")),
    );
    let plan = contract::compile(&long).unwrap();
    let missing = DYNAMIC.admit_on(UIKit, &plan, |_, _| {}).unwrap().missing;
    assert!(missing.contains_key("value.prop.navigationDetent-stops"));
}

#[test]
fn a_sheet_can_limit_its_stops_in_a_tab_stack() {
    let source = r#"routes nav:
  tab reader "/":
    lookup "/lookup" modal detents="120 medium large"
    plain "/plain" modal
  tab other "/other"
component App:
  state editing = false
  view:
    main navigationKey=`${top(nav).id}`:
      for t in nav.tabs key=t.name:
        for e in t.stack key=e.id:
          if e.name == "lookup":
            column navigationKey=`${e.id}` navigationDetent=(editing ? "medium large" : "120"):
              text "Definition"
"#;
    let plan = contract::compile(source).unwrap();
    let report = DYNAMIC
        .admit_on(AdmissionHost::UIKit, &plan, |_, _| {})
        .unwrap();
    assert!(
        !report
            .missing
            .keys()
            .any(|k| k.contains("navigationDetent")),
        "{:?}",
        report.missing
    );
    assert!(crate::native_tables::limits_sheet_stops(&plan));
}

#[test]
fn only_a_page_in_the_route_stack_limits_sheet_stops() {
    let source = r#"routes nav:
  reader "/":
    lookup "/lookup" modal detents="120 medium large"
component App:
  view:
    main navigationKey="detail":
      column navigationKey="detail" navigationPresentation="modal" navigationDetent="200 large":
        text "Detail"
"#;
    let repeated = source
        .replace(
            r#"column navigationKey="detail""#,
            "for word in [\"one\", \"two\"] key=word:\n        column navigationKey=word",
        )
        .replace("        text", "          text");
    for page in [source, &repeated] {
        let plan = contract::compile(page).unwrap();
        let report = DYNAMIC
            .admit_on(AdmissionHost::UIKit, &plan, |_, _| {})
            .unwrap();
        assert!(report.missing.is_empty(), "{:?}", report.missing);
        assert!(!crate::native_tables::limits_sheet_stops(&plan));
    }
}

#[test]
fn adaptive_panel_reserves_detents_for_the_uikit_sheet() {
    let plan = |mode: &str, heights: &str, role: &str| {
        contract::compile(&format!(
            r#"component App:
  view:
    column:
      button "Open" popovertarget="panel"
      column id="panel" popover="{mode}" {role} {heights} navigationGrabber="visible":
        button "Close" popovertarget="panel" popovertargetaction="hide"
"#
        ))
        .unwrap()
    };
    let supports = |p: &Plan, host| {
        let gaps = DYNAMIC.admit_on(host, p, |_, _| {}).unwrap().missing;
        !gaps
            .keys()
            .any(|k| k.contains("navigationDetent") || k.contains("navigationGrabber"))
    };
    use AdmissionHost::*;
    for mode in ["manual", "auto"] {
        let automatic = plan(mode, r#"navigationDetent="auto""#, "");
        assert!(supports(&automatic, UIKit));
        for host in [AppKit, Gtk, AndroidCanvas] {
            assert!(!supports(&automatic, host));
        }
        let p = plan(mode, r#"navigationDetent="medium large""#, "");
        assert!(supports(&p, UIKit));
        assert_eq!(supports(&p, Portable), !cfg!(exact_native));
        for host in [AppKit, Gtk, AndroidCanvas] {
            assert!(!supports(&p, host));
        }
        for invalid in [
            "",
            r#"navigationDetent="""#,
            r#"navigationDetent="fit-content""#,
        ] {
            for host in [UIKit, Portable] {
                assert!(!supports(&plan(mode, invalid, ""), host));
            }
        }
        assert!(!supports(
            &plan(mode, r#"navigationDetent="large""#, r#"role="menu""#),
            UIKit
        ));
    }
}

#[test]
fn native_dialog_sheets_admit_closed_heights_and_grabbers() {
    let compile = |node: &str, attrs: &str| {
        contract::compile(&format!(
            "component App\n  view\n    column\n      {node} {attrs}\n        text \"Contents\"\n"
        ))
        .unwrap()
    };
    let inspect = |plan: &Plan, host| DYNAMIC.admit_on(host, plan, |_, _| {}).unwrap().missing;
    let dialog = r#"dialog id="sheet""#;
    let sheet_hosts = [
        AdmissionHost::UIKit,
        AdmissionHost::AppKit,
        AdmissionHost::AndroidCanvas,
    ];
    let mask = |attrs| native_tables::selection_for_native(&compile(dialog, attrs), false);
    let reader = mask(r#"closedby="none""#);
    assert_ne!(mask(""), reader);
    assert_eq!(mask(r#"navigationGrabber="visible""#), reader);
    assert_eq!(mask(r#"navigationDetent="large""#), reader);
    for heights in [
        "",
        "medium",
        "large",
        "medium large",
        "  medium   large  ",
        "fit-content",
        "fit-content large",
        "45% large",
        "20% medium 100%",
        "128.5 300 large",
    ] {
        for grabber in ["auto", "visible", "hidden"] {
            let plan = compile(
                dialog,
                &format!(r#"navigationDetent="{heights}" navigationGrabber="{grabber}""#),
            );
            for host in sheet_hosts {
                let gaps = inspect(&plan, host);
                assert!(gaps.is_empty(), "{heights}/{grabber}: {gaps:?}");
            }
        }
    }
    let attrs = r#"navigationDetent="medium large" navigationGrabber="hidden""#;
    let refused = |plan: &Plan, host| {
        let gaps = inspect(plan, host);
        for key in ["prop.navigationDetent", "prop.navigationGrabber"] {
            assert_eq!(gaps.get(key), Some(&1), "{key}: {gaps:?}");
        }
    };
    refused(&compile(dialog, attrs), AdmissionHost::Portable);
    for node in [
        "column",
        r#"column navigationKey="route""#,
        r#"dialog id="sheet" popover="auto""#,
    ] {
        let plan = compile(node, attrs);
        for host in sheet_hosts {
            refused(&plan, host);
        }
    }
    let alert = contract::compile(&format!(
        r#"component App
  view
    dialog id="alert" role="alertdialog" aria-label="Notice" {attrs}
      text "Complete"
      button commandfor="alert" command="close"
        text "OK"
"#
    ))
    .unwrap();
    let titled_alert = contract::compile(&format!(
        r#"component App
  view
    column
      dialog id="sheet" role="alertdialog" {attrs}
        text "Title"
        text "Contents"
        button "OK" commandfor="sheet" command="close"
"#
    ))
    .unwrap();
    for host in sheet_hosts {
        refused(&alert, host);
        refused(&titled_alert, host);
    }
    let mut branch = contract::compile(
        r#"component App
  state compact = false
  action toggle
    compact = !compact
  view
    column
      button "Toggle" press=toggle
      dialog id="sheet" navigationDetent=(compact ? "240" : "medium large")
        text "Contents"
"#,
    )
    .unwrap();
    let index = branch.strings.iter().position(|s| s == "240").unwrap();
    branch.strings.set(index, "-1");
    for host in sheet_hosts {
        assert_eq!(
            inspect(&branch, host).get("value.prop.navigationDetent"),
            Some(&1)
        );
    }
    // Seed malformed plan literals after lowering, which also checks authored literals.
    let plan = compile(dialog, attrs);
    let reject = |word: &str, bad: &str, key: &str| {
        let mut seeded = plan.clone();
        let index = plan.strings.iter().position(|s| s == word).unwrap();
        seeded.strings.set(index, bad);
        for host in sheet_hosts {
            let gaps = inspect(&seeded, host);
            assert_eq!(gaps.get(key), Some(&1), "{bad}: {gaps:?}");
        }
    };
    for bad in [
        "medium, large",
        "300px",
        "300pt",
        "large medium",
        "0%",
        "101%",
        "fit-content medium",
    ] {
        reject("medium large", bad, "value.prop.navigationDetent");
    }
    reject("hidden", "shown", "value.prop.navigationGrabber");
}

#[test]
fn an_action_that_nothing_calls_links_no_haptics() {
    for (press, required) in [(" press=go", true), ("", false)] {
        let plan = contract::compile(&format!(
            "component App:\n  action go:\n    haptic(\"success\")\n  view:\n    button \"Go\"{press}\n"
        ))
        .unwrap();
        assert!(any_command(&plan, |name, _| name == "haptic"));
        assert_eq!(haptic_commands_required(&plan), required);
    }
}

/// LLP 1263.004 D13: Android has no swipe groups, and reveals Delete for a row and a card.
#[test]
fn android_takes_a_cards_delete_and_no_authored_swipe_group() {
    let scroll = "scroll height=60 swipeContent=\"row\" swipeTrailing=SwipeActions(ids=[\"go\"], allowsFullSwipe=true) overflow-x=\"scroll\" overflow-y=\"hidden\" scroll-snap-type=\"x mandatory\":\n        row id=\"row\" width=\"100%\" scroll-snap-align=\"start\":\n          text \"Row\"\n        button \"Go\" id=\"go\" press=go width=80";
    for (view, refused) in [
        ("column delete=go:\n        text \"Card\"", None),
        (
            "list:\n        row delete=go:\n          text \"Row\"",
            None,
        ),
        (scroll, Some(1)),
    ] {
        let source = format!(
            "component App:\n  state count = 0\n  action go:\n    count = count + 1\n  view:\n    column width=390 height=600:\n      {view}\n"
        );
        let plan = contract::compile(&source).unwrap();
        let missing = |host| {
            let report = DYNAMIC.admit_on(host, &plan, |_, _| {}).unwrap();
            report.missing.get("value.SwipeActions").copied()
        };
        assert_eq!(missing(AdmissionHost::AndroidCanvas), refused, "{view}");
        assert_eq!(missing(AdmissionHost::UIKit), None, "{view}");
    }
}

/// LLP 1263.004 D14: Android, iOS and macOS report a row's swipe. Android reports nothing else as `toggle`.
#[test]
fn a_swipes_toggle_is_named_on_each_host_that_does_not_report_it() {
    use AdmissionHost::*;
    let row = "column delete=go toggle=changed:\n        text \"Card\"";
    let popover = "column id=\"menu\" popover=\"auto\" toggle=changed:\n        text \"Menu\"";
    for (view, host, refused) in [
        (row, AndroidCanvas, None),
        (row, UIKit, None),
        (row, AppKit, None),
        (row, Gtk, Some("handlers.event.toggle")),
        (popover, AndroidCanvas, Some("handlers.toggle-target")),
        (popover, UIKit, Some("handlers.toggle-target")),
        (popover, Gtk, Some("handlers.event.toggle")),
    ] {
        let source = format!(
            "component App:\n  state shown = false\n  action go:\n    shown = false\n  action changed(e: ToggleEvent):\n    shown = e.newState == \"open\"\n  view:\n    column width=390 height=600:\n      {view}\n"
        );
        let plan = contract::compile(&source).unwrap();
        assert_eq!(presentation::has_swipe_toggles(&plan), view == row);
        let report = DYNAMIC.admit_on(host, &plan, |_, _| {}).unwrap();
        let named = report.missing.keys().filter(|k| k.contains("toggle"));
        assert_eq!(
            named.map(String::as_str).collect::<Vec<_>>(),
            refused.into_iter().collect::<Vec<_>>(),
            "{view}"
        );
    }
}

#[test]
fn android_open_url_share_and_show_file_need_the_command_drain() {
    let compile = |command: &str| {
        contract::compile(&format!(
            "component App:\n  action go:\n    {command}\n  view:\n    button id=\"status\" press=go:\n      text \"Open\"\n"
        )).unwrap()
    };
    let open = compile("openURL(\"app-settings:\")");
    let share = compile("share(text=\"Hi\")");
    let show = compile("showFile(\"app:/data/plan.pdf\")");
    let reply = compile("openURL(\"https://example.com\", \"status\")");
    assert!(open_url_required(&open) && !open_url_required(&reply));
    for host in [AdmissionHost::AndroidCanvas, AdmissionHost::Portable] {
        for drain in [false, true] {
            let mut links = DYNAMIC;
            links.property_mask |= TEXT_ROOT | IMAGE_ERRORS | ORIENTATIONLOCK;
            if drain {
                links.property_mask |= HOST_COMMANDS;
            }
            let missing =
                |plan: &exact_plan::Plan| links.admit_on(host, plan, |_, _| {}).unwrap().missing;
            let canvas = host == AdmissionHost::AndroidCanvas;
            let bridge = canvas && support::URL_ROWS;
            for (plan, key, linked) in [
                (&open, "command.openURL", bridge),
                (&share, "command.share", canvas && support::SHARE_ROWS),
                (&show, "command.showFile", canvas && support::SHOW_ROWS),
            ] {
                assert_eq!(missing(plan).contains_key(key), !(linked && drain), "{key}");
            }
            let refused = missing(&reply);
            assert_eq!(refused.contains_key("command.openURL.reply"), bridge);
            assert_eq!(refused.contains_key("command.openURL"), !bridge);
        }
    }
}

#[test]
fn hosts_that_scroll_a_box_and_read_scrollers_and_ranges() {
    let missing = |host, line: &str| {
        let plan = contract::compile(&format!(
            "component App:\n  state read = false\n  action go:\n    {line}\n  view:\n    scroll id=\"feed\" height=200:\n      button \"Go\" press=go\n      input id=\"docs\" type=\"file\" display=\"none\" aria-label=\"Documents\"\n"
        ))
        .unwrap();
        let mut links = DYNAMIC;
        links.property_mask |= HOST_COMMANDS;
        links.admit_on(host, &plan, |_, _| {}).unwrap().missing
    };
    for host in [
        AdmissionHost::UIKit,
        AdmissionHost::AppKit,
        AdmissionHost::AndroidCanvas,
        AdmissionHost::Gtk,
        AdmissionHost::Portable,
    ] {
        let apple = matches!(host, AdmissionHost::UIKit | AdmissionHost::AppKit);
        let page = matches!(host, AdmissionHost::Gtk | AdmissionHost::AndroidCanvas);
        for (key, call) in [
            ("command.scrollBy", "scrollBy(\"feed\", 0, 200)"),
            ("command.scrollBy.page", "scrollBy(0, 200)"),
            ("stdlib.scrollMetrics", "let m = scrollMetrics(\"feed\")"),
            ("stdlib.rangeFrame", "let r = rangeFrame(\"feed\", 0, 1)"),
            ("stdlib.elementFromPoint", "let e = elementFromPoint(0, 0)"),
            (
                "stdlib.elementsFromPoint",
                "let e = elementsFromPoint(0, 0)",
            ),
            ("command.showPicker", "showPicker(\"docs\")"),
        ] {
            let missing = missing(host, call);
            let reads = match key {
                "stdlib.rangeFrame" => apple || host == AdmissionHost::Gtk,
                "command.scrollBy.page"
                | "stdlib.elementFromPoint"
                | "stdlib.elementsFromPoint" => page,
                "command.showPicker" => {
                    apple
                        || host == AdmissionHost::Gtk
                        || (host == AdmissionHost::AndroidCanvas && support::PICKER_ROWS)
                }
                _ => apple || page,
            };
            assert_eq!(missing.contains_key(key), !reads, "{missing:?}");
        }
    }
}

#[test]
fn orientationlock_requires_its_own_consumer_and_a_wired_host() {
    let plan = contract::compile(
        "component App\n  view\n    column orientationlock=\"current\"\n      text \"a\"\n",
    )
    .unwrap();
    assert!(orientationlock_required(&plan));
    assert!(!wakelock_required(&plan));
    check_screen_column(PropId::Orientationlock, support::ORIENTATION_ROWS);
    // A reader cannot consume a column the product omitted.
    let without_columns = DYNAMIC
        .with_orientationlock(true)
        .admit_linked::<false, 0>(&plan)
        .unwrap();
    assert!(without_columns.missing.contains_key("prop.orientationlock"));
    for (name, host) in SCREEN_HOSTS {
        for linked in [false, true] {
            let links = DYNAMIC.with_wakelock(!linked).with_orientationlock(linked);
            let admission = links.admit_on(host, &plan, |_, _| {}).unwrap();
            let allowed = linked
                && support::ORIENTATION_ROWS
                && !matches!(host, AdmissionHost::AppKit | AdmissionHost::Gtk);
            assert_eq!(
                admission.missing.contains_key("prop.orientationlock"),
                !allowed,
                "{name} linked={linked}"
            );
            assert_eq!(links.selection(), DYNAMIC.selection());
        }
    }
}

#[test]
fn seeded_portable_copy_needs_both_the_command_link_and_the_writer() {
    let plan = contract::compile(
        r#"component App:
  action copy:
    copyText("tea")
  view:
    button "Copy" press=copy
"#,
    )
    .unwrap();
    for linked in [false, true] {
        for command in [None, DYNAMIC.clipboard] {
            let links = Links {
                clipboard: command,
                ..DYNAMIC.with_clipboard_writer(linked)
            };
            let checked = links
                .admit_on(AdmissionHost::Portable, &plan, |_, _| {})
                .unwrap();
            assert_eq!(
                checked.missing.contains_key("command.copyText"),
                !(linked && command.is_some()),
                "linked={linked}, command={}",
                command.is_some()
            );
        }
    }
}

#[cfg(feature = "desktop-audio")]
#[test]
fn seeded_desktop_audio_requires_its_own_presenter() {
    let compile = |leaf: &str| {
        contract::compile(&format!(
            r#"component App:
  state paused = true
  action finish:
    paused = true
  action reject(reason: string):
    paused = true
  action clock(seconds: number):
    paused = seconds == 0
  view:
    column:
      {leaf}
"#
        ))
        .unwrap()
    };
    let audio = r#"audio "track" paused=paused ended=finish error=reject"#;
    let links = Links {
        native: Some(&native_tables::NativeTables::DESKTOP_AUDIO),
        ..DYNAMIC
    };
    let admits = |links: Links, leaf: &str| {
        links
            .admit_on(AdmissionHost::Portable, &compile(leaf), |_, _| {})
            .unwrap()
            .missing
            .is_empty()
    };
    assert!(!admits(DYNAMIC, audio));
    assert!(admits(links, audio));
    assert!(admits(links, r#"audio "track""#));
    let movies = Links {
        native: Some(&native_tables::NativeTables::DESKTOP_VIDEO),
        ..DYNAMIC
    };
    assert!(admits(movies, audio));
    let video = audio.replace("audio ", "video ");
    assert!(admits(movies, &video));
    let speed = Links {
        native: Some(&const { native_tables::NativeTables::DESKTOP_VIDEO.with_media_rate(true) }),
        ..DYNAMIC
    };
    let adjustable = Links {
        native: Some(&const { native_tables::NativeTables::DESKTOP_VIDEO.with_media_volume(true) }),
        ..DYNAMIC
    };
    assert!(!admits(speed, r#"button "Go" ratechange=finish"#));
    for leaf in [audio, &video] {
        let quiet = format!("{leaf} volume=0.25 muted=paused");
        assert!(!admits(movies, &quiet));
        assert!(admits(adjustable, &quiet));
        assert!(!admits(adjustable, &format!("{quiet} loop=true")));
        let fast = format!("{leaf} playbackRate=1.5");
        assert!(!admits(adjustable, &fast));
        assert!(admits(speed, &fast));
        let reported = format!("{fast} ratechange=finish");
        assert!(admits(speed, &reported));
        assert!(!admits(adjustable, &reported));
        assert!(!admits(speed, &quiet));
    }
    let timed = Links {
        native: Some(&const { native_tables::NativeTables::DESKTOP_VIDEO.with_media_time(true) }),
        ..DYNAMIC
    };
    let seek = contract::compile(
        r#"component App:
  action jump:
    fastSeek("track", 10)
  view:
    column:
      audio "music" id="track"
      button "Jump" press=jump
"#,
    )
    .unwrap();
    let seeking = Links {
        native: Some(
            &const {
                native_tables::NativeTables::DESKTOP_AUDIO
                    .with_media_time(true)
                    .with_media_seek(true)
            },
        ),
        ..DYNAMIC
    };
    for (presenter, allowed) in [(links, false), (timed, false), (seeking, true)] {
        let checked = presenter
            .admit_on(AdmissionHost::Portable, &seek, |_, _| {})
            .unwrap();
        assert_eq!(checked.missing.contains_key("command.fastSeek"), !allowed);
    }
    for handler in ["timeupdate", "durationchange"] {
        for leaf in [audio, &video] {
            let element = format!("{leaf} {handler}=clock");
            assert!(!admits(movies, &element));
            assert!(!admits(links, &element));
            assert!(admits(timed, &element));
        }
    }
    for option in ["controls=true", "loop=true", "muted=true", "playbackRate=2"] {
        assert!(!admits(movies, &format!("{video} {option}")));
    }
    for leaf in [
        &format!("{audio} controls=true"),
        &format!("{audio} volume=0.5"),
        &format!("{audio} loop=true"),
        r#"video "track""#,
        &audio.replace("audio ", "video "),
        r#"image "plant.png" error=reject"#,
    ] {
        assert!(!admits(links, leaf), "{leaf}");
    }
}

#[test]
fn android_pan_needs_one_drag_owner() {
    let source = r#"component App:
  state x = 0
  action shift(dx: number, dy: number):
    x = x + dx
  view:
    view pan=shift
"#;
    for extra in [
        "",
        r#" gesture="swipe(both, knee=28, commit=56)""#,
        r#" reorderFor="items""#,
        r#" heightDragFor="sheet""#,
        r#" transformDragFor="photo""#,
    ] {
        let plan =
            contract::compile(&source.replace("pan=shift", &format!("pan=shift{extra}"))).unwrap();
        let check = DYNAMIC
            .admit_on(AdmissionHost::AndroidCanvas, &plan, |_, _| {})
            .unwrap();
        if extra.is_empty() {
            assert!(check.missing.is_empty(), "{:?}", check.missing);
            assert_eq!(presentation::resolve(&plan)[0].1.touch, 4);
        } else {
            assert_eq!(
                check.missing.get("handlers.pan-target"),
                Some(&1),
                "{extra}"
            );
        }
    }
}

#[test]
fn every_host_admits_a_swipe_that_cancels_a_press_at_its_knee() {
    use AdmissionHost::*;
    let source = r#"component App:
  state n = 0
  action more:
    n = n + 1
  view:
    column gesture="swipe(both, cancel-press=knee)" swiperight=more:
      button "More" press=more
"#;
    let plan = contract::compile(source).unwrap();
    for host in [Gtk, AndroidCanvas, AndroidHybrid, UIKit, AppKit, Portable] {
        let gaps = DYNAMIC.admit_on(host, &plan, |_, _| ()).unwrap();
        let gesture = |key: &&String| key.starts_with("prop.gesture");
        assert_eq!(gaps.missing.keys().find(gesture), None, "{}", host as u8);
    }
}

#[test]
fn only_a_host_that_plays_a_swipe_cue_takes_the_choice() {
    use AdmissionHost::*;
    let both = r#""swipe(both, haptic=both)""#;
    let none = r#""swipe(both, haptic = none , knee=64)""#;
    let bound = r#"(n > 1 ? "swipe(both, haptic=both)" : "swipe(both, haptic=none)")"#;
    let quiet = r#"(n > 1 ? "swipe(both, haptic=none)" : "swipe(both)")"#;
    let cut = "`swipe(both, haptic=none${n > 1 ? \", knee=30\" : \"\"})`";
    let built = "`swipe(both, haptic=${n > 1 ? \"both\" : \"none\"})`";
    for (gesture, refused) in [
        (r#""swipe(both)""#, &[][..]),
        (both, &[Gtk]),
        (none, &[]),
        (bound, &[Gtk]),
        (quiet, &[]),
        (cut, &[]),
        (built, &[Gtk]),
        (r#""swipe(both, haptic=outward)""#, &[Gtk]),
    ] {
        let source =
            format!("component App:\n  state n = 0\n  view:\n    column gesture={gesture}\n");
        let plan = contract::compile(&source).unwrap();
        for host in [Portable, Gtk, UIKit, AppKit, AndroidCanvas, AndroidHybrid] {
            let mut sites = 0;
            let gaps = DYNAMIC.admit_on(host, &plan, |at, key| {
                let named = matches!(at, AdmissionSite::NodeBinding(..));
                sites += usize::from(named && key == presentation::SWIPE_HAPTIC);
            });
            let missing = gaps.unwrap().missing;
            let count = missing.get(presentation::SWIPE_HAPTIC).copied();
            let expected = usize::from(refused.contains(&host));
            let host = host as u8;
            assert_eq!(
                (count.unwrap_or(0) as usize, sites),
                (expected, expected),
                "{host} {gesture}"
            );
        }
    }
}

#[cfg(exact_native)]
#[test]
fn viewport_fit_can_follow_the_top_route_only_with_valid_results() {
    let missing = |yes: &str, no: &str| {
        let plan = contract::compile(&format!(
            r#"routes nav
  contained "/"
  covered "/covered"
component App
  view
    main viewport-fit=(top(nav).name == "covered" ? "{yes}" : "{no}")
      text "Reading"
"#
        ))
        .unwrap();
        DYNAMIC
            .admit_on(AdmissionHost::UIKit, &plan, |_, _| {})
            .unwrap()
            .missing
    };
    for fallback in ["auto", "contain"] {
        let gaps = missing("cover", fallback);
        assert!(gaps.is_empty(), "{gaps:?}");
    }
    for (yes, no) in [("unknown", "auto"), ("cover", "unknown")] {
        assert_eq!(missing(yes, no).get("value.prop.viewportFit"), Some(&1));
    }
}

#[cfg(exact_native)]
#[test]
fn apple_hosts_take_file_filters_on_native_drop_targets() {
    for (accepted, gap) in [
        ("x-exact/card", None),
        ("x-exact/card, x-exact/note", Some(&1)),
        ("x-exact/card ", Some(&1)),
        ("X-Exact/card", Some(&1)),
        ("text/plain", Some(&1)),
        ("text/uri-list", Some(&1)),
        ("x-exact/card,.csv", Some(&1)),
        ("files", Some(&1)),
        ("text/csv", Some(&1)),
        ("text/csv,.csv", Some(&1)),
        ("image/*, .csv", Some(&1)),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state got = false
  action take:
    got = true
  view:
    column dropAccept="{accepted}" drop=take:
      text `${{got}}`
"#
        ))
        .unwrap();
        for host in [
            AdmissionHost::UIKit,
            AdmissionHost::AppKit,
            AdmissionHost::AndroidCanvas,
        ] {
            let missing = DYNAMIC.admit_on(host, &plan, |_, _| {}).unwrap().missing;
            let filter = matches!(
                accepted,
                "files" | "text/csv" | "text/csv,.csv" | "image/*, .csv"
            );
            let expected = if host != AdmissionHost::AndroidCanvas && filter {
                None
            } else {
                gap
            };
            assert_eq!(missing.get("value.prop.dropAccept"), expected, "{accepted}");
        }
    }
}

#[cfg(exact_native)]
#[test]
fn a_canvas_asks_for_a_text_keyboard_or_none_and_a_view_for_no_keyboard() {
    let missing = |tag, mode| {
        let plan = contract::compile(&format!(
            r#"component App
  state on = false
  action hear(key: string)
    on = !on
  view
    column
      {tag} tabindex=0 inputmode={mode} keydown=hear
"#
        ))
        .unwrap();
        DYNAMIC
            .admit_on(AdmissionHost::UIKit, &plan, |_, _| {})
            .unwrap()
            .missing
    };
    for mode in [r#""text""#, r#"(on ? "text" : "none")"#] {
        assert!(missing("canvas", mode).is_empty(), "{mode}");
    }
    for (tag, mode) in [
        ("canvas", r#""email""#),
        ("canvas", r#"(on ? "numeric" : "none")"#),
        ("view", r#""text""#),
        ("view", r#""none""#),
    ] {
        assert_eq!(
            missing(tag, mode).get("value.prop.inputMode"),
            Some(&1),
            "{tag} {mode}"
        );
    }
}

/// A size can matter to the host when no layout box moves. The node it is mounted at decides
/// that. Each bind gets a plan whose nodes name no binding, so a search of them for a
/// rectangle panics. The plan is searched for datasets once in a mount and never in admission.
#[test]
fn a_mounted_node_decides_whether_its_width_and_height_are_tracked() {
    use crate::native_tables::DATASET_SCANS;
    const STYLES: StyleUnit = StyleUnit {
        bind: Some(|p, b, parse, at| {
            let mut p = p.clone();
            let past_the_end = p.bindings.len() as u32;
            for node in p.nodes.to_mut() {
                node.node_type = NodeType::SvgRect as u8;
                node.bindings.start = past_the_end;
                node.bindings.len = 1;
            }
            bind_painted_style(&p, b, parse, at)
        }),
        ..*DYNAMIC.styles.unwrap()
    };
    let links = Links {
        styles: Some(&STYLES),
        ..DYNAMIC
    };
    let compile = |handle: &str, tall: u32| {
        contract::compile(&format!(
            r#"theme:
  short = "5px"
  tall = "{tall}px"

component App:
  state wide = 10
  action grow:
    wide = 20
  view:
    column testId="root":
      button "Grow" testId="grow" press=grow
      view testId="handle" height=20 {handle}
      svg width=40 height=40 viewBox="0 0 40 40":
        rect testId="rectangle" width=(wide + 1) height=(wide == 10 ? "short" : "tall") fill="red"
      view testId="first" width=(wide + 1) height=(wide + 2)
      view testId="second" width=(wide == 10 ? 3 : 4) height=(wide == 10 ? "short" : "tall")
"#
        ))
        .unwrap()
    };
    let tracked = |session: &Session| {
        ["rectangle", "first", "second"].map(|name| {
            let slot = session.target(name).unwrap();
            let node = session.reader().get(slot).unwrap();
            [StyleId::Width, StyleId::Height].map(|id| {
                node.properties
                    .style_choice(id as u16)
                    .map(|units| units / 64)
            })
        })
    };
    let gesture = "gesture=\"height-drag(min=0,max=300,detents=0 180)\"";
    for (handle, any_height) in [("", false), (gesture, true)] {
        let plan = compile(handle, 6);
        let height = |points| any_height.then_some(points);
        DATASET_SCANS.set(0);
        let admitted = Admitted::<true, { u32::MAX }>::new(&plan, links).unwrap();
        assert_eq!(DATASET_SCANS.get(), 0, "admission");
        let mut session = admitted
            .boot(1, Constraints::new(20480, 40960), "/", 0.)
            .unwrap();
        assert_eq!(DATASET_SCANS.get(), 1, "boot");
        let sizes = |wide: u32, token: u32| {
            [
                [Some(wide + 1), Some(token)],
                [None, height(wide + 2)],
                [None, height(token)],
            ]
        };
        assert_eq!(tracked(&session), sizes(10, 5), "boot, {handle:?}");
        let grow = session.target("grow").unwrap();
        session
            .dispatch(grow, exact_plan::EventKind::Press, None)
            .unwrap();
        assert_eq!(tracked(&session), sizes(20, 6), "turn, {handle:?}");
        let root = session.target("root").unwrap();
        session
            .replace_design_plan(PlanRef::new(compile(handle, 9)), links, &[root])
            .unwrap();
        assert_eq!(tracked(&session), sizes(20, 9), "edit, {handle:?}");
        assert_eq!(DATASET_SCANS.get(), 2, "edit");
    }
}

/// The host draws a rectangle at its size whatever the plan's datasets are, and a product whose
/// sizes all move a layout box binds them without the tracking.
#[test]
fn a_boot_searches_for_datasets_only_with_a_style_that_tracks_a_height() {
    use crate::native_tables::DATASET_SCANS;
    const STYLES: StyleUnit = StyleUnit {
        bind: Some(bind_style),
        ..*DYNAMIC.styles.unwrap()
    };
    let links = Links {
        styles: Some(&STYLES),
        ..DYNAMIC
    };
    let view = "view width=(wide ? 1 : 2) height=(wide ? 3 : 4)";
    let rectangle = "svg width=40 height=40 viewBox=\"0 0 40 40\":
        rect width=(wide ? 1 : 2) height=(wide ? 3 : 4)";
    for (content, links, scans) in [
        (view, DYNAMIC, 1),
        (view, links, 0),
        (rectangle, DYNAMIC, 0),
    ] {
        let compile = |color: &str| {
            contract::compile(&format!(
                r#"theme:
  ink = "{color}"

component App:
  state wide = true
  view:
    column testId="root" color="ink":
      {content}
"#
            ))
            .unwrap()
        };
        let plan = compile("#111111");
        let admitted = Admitted::<true, { u32::MAX }>::new(&plan, links).unwrap();
        DATASET_SCANS.set(0);
        let mut session = admitted
            .boot(1, Constraints::new(20480, 40960), "/", 0.)
            .unwrap();
        assert_eq!(DATASET_SCANS.get(), scans, "boot, {content}");
        let root = session.target("root").unwrap();
        session
            .replace_design_plan(PlanRef::new(compile("#222222")), links, &[root])
            .unwrap();
        assert_eq!(DATASET_SCANS.get(), 2 * scans, "edit, {content}");
    }
}

#[test]
fn appkit_wheel_events_require_native_rows_in_products() {
    let lookup = DYNAMIC.target_lookup::<UNREAD_ROWS>(AdmissionHost::AppKit);
    for key in APPKIT_WHEEL_KEYS.split_whitespace() {
        assert_eq!(
            lookup(key).is_some(),
            cfg!(any(not(exact_core_product), exact_native)),
            "{key}"
        );
    }
}

#[test]
fn android_controls_cannot_present_motion_on_an_overlay() {
    let panel = ":\n      input aria-label=\"Title\"";
    for (node, content, turns, moves) in [
        ("view", "", true, true),
        ("view", panel, false, true),
        (r#"input aria-label="Title""#, "", false, false),
        (r#"scroll height=40"#, panel, false, false),
        (r#"view height=40 overflow="hidden""#, panel, false, true),
        (r#"view height=40 overflow-y="auto""#, panel, false, false),
        (r#"view width=40 overflow-x="scroll""#, panel, false, false),
        (r#"dialog id="d""#, panel, false, false),
        (r#"view id="m" popover="auto""#, panel, false, false),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    {node} rotate=\"30deg\" -exact-layout-transition=\"1s linear\"{content}\n"
        ))
        .unwrap();
        for controls in [0, CONTROLS] {
            let mut links = DYNAMIC;
            links.property_mask |= controls;
            let report = links
                .admit_on(AdmissionHost::AndroidCanvas, &plan, |_, _| {})
                .unwrap();
            for (key, plays) in [
                ("value.style.rotate", turns),
                ("value.style.rotate_axis", turns),
                ("value.style.layout_transition", moves),
            ] {
                assert_eq!(
                    report.missing.contains_key(key),
                    !plays,
                    "{node} {content} {controls} {key}"
                );
            }
        }
    }
}

/// An Android host flies a shared element that has no layout transition of its own (LLP 1013.000).
#[test]
fn a_shared_element_tells_android_that_it_turns_its_motion_off() {
    let bits = |attributes: &str, host| {
        let source = format!("component App:\n  view:\n    text \"Find\" {attributes}\n");
        let plan = contract::compile(&source).unwrap();
        let rows = presentation::resolve_for(&plan, None, host);
        rows.iter()
            .map(|(_, row)| row.transitions)
            .collect::<Vec<_>>()
    };
    let none = r#"-exact-layout-transition="none""#;
    let shared = format!("sharedElement=\"label\" {none}");
    for host in [AdmissionHost::AndroidCanvas, AdmissionHost::AndroidHybrid] {
        assert_eq!(bits(&shared, host), [16]);
        assert!(bits(none, host).is_empty());
        assert!(bits("sharedElement=\"label\"", host).is_empty());
    }
    assert!(bits(&shared, AdmissionHost::UIKit).is_empty());
}

#[test]
fn page_target_needs_a_declared_platform_and_a_matching_provider() {
    let source = r#"type Facts = { platform: string }
component App:
  resource page = exactPage() as shape Facts
  view:
    text "Ready"
"#;
    let mut plan = contract::compile(source).unwrap();
    plan.bind_page_target(exact_plan::page::HOST_PLATFORM)
        .unwrap();
    let plan = Plan::decode(&plan.encode()).unwrap();
    assert_eq!(plan.page_platform(), Some(std::env::consts::OS));
    assert_eq!(DYNAMIC.admit(&plan).unwrap().used["table.page_targets"], 1);
    let mut foreign = contract::compile(source).unwrap();
    let target = if cfg!(target_os = "android") {
        "ios"
    } else {
        "android"
    };
    foreign.bind_page_target(target).unwrap();
    assert_eq!(DYNAMIC.admit(&foreign).is_err(), cfg!(exact_core_product));
    let links = Links {
        data: Some(SOURCES),
        ..DYNAMIC
    };
    assert_eq!(links.admit(&plan).unwrap().missing["table.page_targets"], 1);

    let mut builder = PlanBuilder::from_plan(
        contract::compile(&source.replace("platform: string", "onLine: bool")).unwrap(),
    );
    let platform = builder.str("android");
    let mut stray = builder.finish().unwrap();
    stray
        .page_targets
        .push(exact_plan::PageTargetsRow { platform });
    assert!(matches!(
        Plan::decode(&stray.encode()),
        Err(exact_plan::PlanError::BadReference {
            table: "page_targets",
            ..
        })
    ));
}

#[test]
fn a_portable_page_refuses_an_incompatible_target_before_binding() {
    let mut plan = contract::compile(
        r#"enum Browser = *"web" | "ios"
type Facts = { platform: Browser }
component App:
  resource page = exactPage() as shape Facts
  view:
    text page.platform
"#,
    )
    .unwrap();
    let bytes = plan.encode();
    assert!(plan.bind_page_target("android").is_err());
    assert_eq!(bytes, plan.encode());
    assert!(
        PlanInput::decode::<{ exact_plan::table_id::BASE_MASK }>(&bytes)
            .unwrap()
            .for_page_target("android")
            .is_err()
    );
}

#[test]
fn an_android_host_links_the_key_route_for_a_tab_stop_that_hears_keys() {
    // The key route, and the canvas that opens the software keyboard.
    for (body, links) in [
        ("canvas tabindex=0 keydown=hear", (true, false)),
        (
            "canvas tabindex=0 keydown=hear inputmode=\"text\"",
            (true, true),
        ),
        ("view tabindex=0 keydown=hear", (true, false)),
        ("view keydown=hear", (false, false)),
        ("canvas tabindex=0", (false, false)),
        (
            "input keydown=hear tabindex=0 inputmode=\"text\" aria-label=\"A\"",
            (true, false),
        ),
        ("input aria-label=\"A\"", (false, false)),
        ("canvas tabindex=0 keyup=hear", (true, false)),
        (
            "column keydown=hear:\n        input aria-label=\"A\"",
            (false, false),
        ),
        (
            "column keycapture=hear:\n        input aria-label=\"A\"",
            (true, false),
        ),
        (
            "column keycapture=hear:\n        text last\n      input aria-label=\"A\"",
            (false, false),
        ),
        (
            "input type=\"checkbox\" keydown=hear aria-label=\"A\"",
            (false, false),
        ),
    ] {
        let plan = |stop: &str| {
            contract::compile(&format!(
            "component App:\n  state last = \"\"\n  action hear(k: string):\n    last = k{stop}\n  view:\n    column:\n      {body}\n"
        ))
        .unwrap()
        };
        let quiet = plan("");
        assert_eq!(
            (
                routes_keys(&quiet),
                canvas_keyboard(&quiet, &[EventKind::Key])
            ),
            links,
            "{body}"
        );
        // The route carries `stopPropagation()` for any key.
        let stops = plan("\n    stopPropagation()");
        assert_eq!(
            (
                routes_keys(&stops),
                canvas_keyboard(&stops, &[EventKind::Key])
            ),
            (true, links.1),
            "{body}"
        );
    }
}

/// An app with native views on Linux compiles this crate with `exact_native`.
#[test]
fn seeded_desktop_hosts_stop_a_key_and_no_press() {
    for host in [AdmissionHost::Portable, AdmissionHost::Gtk] {
        for (handler, param, refused) in [("keydown", "(k: string)", false), ("press", "", true)] {
            let plan = contract::compile(&format!(
                "component App:\n  state last = \"\"\n  action stop{param}:\n    last = \"x\"\n    stopPropagation()\n  view:\n    column:\n      button \"Go\" {handler}=stop\n      text last\n"
            ))
            .unwrap();
            let report = DYNAMIC.admit_on(host, &plan, |_, _| {}).unwrap();
            assert_eq!(
                report.missing.contains_key("command.stopPropagation"),
                refused,
                "{handler}: {:?}",
                report.missing
            );
        }
    }
}

#[test]
fn routes_render_cached_is_admitted_on_native_hosts() {
    let plan = contract::compile(
        r#"routes nav
  home "/" render=cached Home
component App
  view
    main navigationKey=`${top(nav).id}`
      outlet
component Home
  view
    text "Home"
"#,
    )
    .unwrap();
    for host in [
        AdmissionHost::Portable,
        AdmissionHost::UIKit,
        AdmissionHost::AppKit,
        AdmissionHost::AndroidCanvas,
    ] {
        let report = DYNAMIC.admit_on(host, &plan, |_, _| {}).unwrap();
        assert!(
            !report.missing.contains_key("routes.render.cached"),
            "unexpected refusal on host: {:?}",
            report.missing
        );
        assert_eq!(report.used.get("routes.render.cached"), Some(&1));
    }
}

#[test]
fn hosts_that_keep_a_dragged_item_in_the_app() {
    use AdmissionHost::*;
    let plan = |offer: &str, action: &str| {
        contract::compile(&format!(
            r#"component App:
  state done = ""
  action finish{action}
  view:
    link href="/a" draggable=true dataTransfer=DataTransfer({offer}) dragend=finish:
      text done
"#
        ))
        .unwrap()
    };
    let private = r#"type="x-exact/card", data="a", effectAllowed="move""#;
    let public = r#"text="A", type="x-exact/card", data="a""#;
    let reads = "(e: DragEvent):\n    done = e.dropEffect";
    let plain = ":\n    done = \"yes\"";
    let (item, record) = ("value.prop.dataTransfer", "handlers.dragend-event");
    for (offer, action, keys) in [
        (private, reads, vec![record, item]),
        (private, plain, vec![item]),
        (public, reads, vec![record]),
        (public, plain, vec![]),
    ] {
        let plan = plan(offer, action);
        for host in [UIKit, AppKit, AndroidCanvas, AndroidHybrid, Gtk, Portable] {
            let mut sites = Vec::new();
            let admitted = DYNAMIC.admit_on(host, &plan, |_, key| sites.push(key.to_owned()));
            let missing = admitted.unwrap().missing;
            let expected = if matches!(host, UIKit | AppKit | Gtk | Portable) {
                vec![]
            } else {
                keys.clone()
            };
            let ours: Vec<_> = missing
                .keys()
                .map(String::as_str)
                .filter(|key| [item, record].contains(key))
                .collect();
            assert_eq!(ours, expected, "{} {offer} {action}", host as u8);
            assert!(expected.iter().all(|key| sites.iter().any(|s| s == key)));
        }
    }
}

/// A list that names only values of a drawing leaves the box to its gesture, as an omitted one does.
#[test]
fn only_none_turns_off_the_spring_of_a_gesture() {
    let off = |node: &str, parse| {
        let source = format!(
            "component App:\n  view:\n    column:\n      {node} gesture=\"pan\" transition="
        );
        ["none", " NONE ", "", "stroke-dashoffset 1s", "translate 1s"].map(|text| {
            let plan = contract::compile(&format!("{source}\"{text}\"\n")).unwrap();
            let rows = presentation::resolve_for(&plan, parse, AdmissionHost::AndroidCanvas);
            rows.iter()
                .any(|(_, row)| row.timing[2].curve == u32::MAX && row.transitions == 1 | 4 | 128)
        })
    };
    for parse in [
        None,
        Some(presentation::css_declaration as crate::StyleLink),
    ] {
        let svg = "svg width=10 height=10 viewBox=\"0 0 10 10\"";
        assert_eq!(off("view", parse), [true, true, false, false, false]);
        assert_eq!(off(svg, parse), [true, true, false, false, false]);
    }
}

/// The canvas refuses the bit on every other element.
#[test]
fn only_a_scroll_that_zooms_keeps_manipulation() {
    let touches = |zoom: &str| {
        let source = format!(
            r#"component App:
  view:
    scroll height=200 {zoom} touch-action="manipulation":
      button "Next" touch-action="manipulation"
"#
        );
        let plan = contract::compile(&source).unwrap();
        let rows = presentation::resolve(&plan);
        rows.iter().map(|(_, row)| row.touch).sum::<u32>()
    };
    assert_eq!([touches("-exact-max-zoom=4"), touches("")], [32, 0]);
}

#[test]
fn gtk_admits_hover_boxes_and_only_sized_symbols_in_a_paragraph() {
    for (image, accepted) in [
        (r#"image "symbol:star" width=12 height=10"#, true),
        (r#"image "symbol:star" width=12"#, false),
        (r#"image "photo.png" width=12 height=10"#, false),
    ] {
        let plan = contract::compile(&format!(
            r#"component Status:
  state left = 0
  action point(inside: bool, e: HoverEvent):
    left = e.x
  view:
    text hover=point user-select="text":
      text hover=point:
        {image}
        text " ready"
"#
        ))
        .unwrap();
        let missing = DYNAMIC
            .admit_on(AdmissionHost::Gtk, &plan, |_, _| {})
            .unwrap()
            .missing;
        assert!(
            !missing.contains_key("value.style.user_select"),
            "{missing:?}"
        );
        assert!(!missing.contains_key("handlers.hover-event"), "{missing:?}");
        assert!(
            !missing.contains_key("nodes.parent.non-container"),
            "{missing:?}"
        );
        assert_eq!(
            missing.contains_key("nodes.image-in-text"),
            !accepted,
            "{image}: {missing:?}"
        );
    }
}

#[test]
fn only_a_linux_markdown_field_reports_the_formats_of_its_selection() {
    let missing = |host, field: &str| {
        let plan = contract::compile(&format!(
            "component App:\n  state flag = true\n  action hear(s: MarkdownSelection):\n    flag = s.mixed\n  action plain(e: InputEvent):\n    flag = e.isComposing\n  view:\n    {field} aria-label=\"Draft\" value=\"a\"\n"
        ))
        .unwrap();
        DYNAMIC.admit_on(host, &plan, |_, _| {}).unwrap().missing
    };
    let markdown = "textarea markup=\"markdown\" select=hear";
    let bound = "textarea markup=(flag ? \"markdown\" : \"none\") select=hear";
    for field in [markdown, bound] {
        let gtk = missing(AdmissionHost::Gtk, field);
        assert!(gtk.is_empty(), "{field}: {gtk:?}");
    }
    for field in [
        "textarea select=plain",
        "textarea markup=\"none\" select=plain",
        "input select=plain",
    ] {
        let gtk = missing(AdmissionHost::Gtk, field);
        let target = gtk.get("handlers.select-target");
        assert_eq!(target, Some(&1), "{field}: {gtk:?}");
    }
    for host in [
        AdmissionHost::UIKit,
        AdmissionHost::AppKit,
        AdmissionHost::AndroidCanvas,
        AdmissionHost::Portable,
    ] {
        assert!(missing(host, markdown).contains_key("handlers.event.select"));
    }
}
