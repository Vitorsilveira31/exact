use crate::{build_unmeasured, regressions_tests::fixture};
use std::fs;

const EXIT: &str = "-exact-exit-animation";
const LAYOUT: &str = "-exact-layout-transition";

fn compare_pages(name: &str, value: &str) {
    let live = r#"component App:
  state shown = true
  action toggle:
    shown = !shown
  view:
    column:
      button "Toggle" press=toggle
      if shown:
        text "First" height=32@exit
      text "Row" height=32@layout"#;
    let literal = "component App:\n  view:\n    text \"Row\" height=32";
    let publish = |body: &str| {
        let source = format!("keyframes leave:\n  to opacity=0\n{body}\n");
        let (_dir, mut request) = fixture(&source);
        request.development = false;
        let page = crate::prepare(&request).unwrap();
        let check = crate::check_source(&request.app.join("app.contract"), &source);
        for findings in [check, page.warnings] {
            assert!(findings.is_empty(), "{findings:?}");
        }
        page.files
    };
    let plain = publish(literal);
    let commented =
        format!("{literal}\n    // {name}={value:?}\n    /- text \"Off\" {name}={value:?}");
    assert!(plain == publish(&commented));
    assert!(plain == publish(&format!("{literal} {name}={value:?}")));

    let row = |declaration: &str| {
        live.replace("@exit", if name == EXIT { declaration } else { "" })
            .replace("@layout", if name == LAYOUT { declaration } else { "" })
    };
    let bound = format!(r#" {name}=(shown ? "{value}" : "none")"#);
    let [plain, live] = ["", &bound].map(|declaration| publish(&row(declaration)));
    let (helper, mark) = if name == LAYOUT {
        ("ResizeObserver", "data-exact-move")
    } else {
        ("exitCopies", "exit:")
    };
    for part in [helper, mark] {
        let has = |files: &std::collections::BTreeMap<String, Vec<u8>>| {
            files
                .values()
                .any(|f| String::from_utf8_lossy(f).contains(part))
        };
        assert_eq!((has(&plain), has(&live)), (false, true), "{part}");
    }
}

#[test]
fn only_interactive_pages_with_a_departing_element_pay_for_exits() {
    compare_pages(EXIT, "leave 2s");
}

#[test]
fn only_interactive_pages_with_a_moving_element_pay_for_layout_transitions() {
    compare_pages(LAYOUT, "2s ease");
}

#[test]
fn only_an_app_that_skips_transitions_pays_for_it_and_none_loads_the_motion_library() {
    let publish = |command: &str| {
        let source = format!(
            r#"component App:
  state wide = false
  action restore:
    wide = !wide
    {command}
  view:
    button press=restore width=(wide ? 80 : 40) -exact-layout-transition="200ms ease":
      text "Restore"
"#
        );
        let (_dir, request) = fixture(&source);
        crate::prepare(&request).unwrap().files
    };
    for (command, still) in [("motion(transition=\"none\")", true), ("blur()", false)] {
        let files = publish(command);
        let page = files.iter().find(|(name, _)| name.ends_with("index.html"));
        let page = String::from_utf8_lossy(&page.unwrap().1);
        // The command dispatches it before and after the patch, and the layout script hears it.
        assert_eq!(page.contains("exact-still"), still, "{command}");
        assert!(files.iter().all(|(name, _)| !name.ends_with(".wasm")));
    }
}

#[test]
fn only_an_app_that_waits_for_a_motion_pays_for_it() {
    let publish = |command: &str| {
        let source = format!(
            r#"component App:
  state wide = false
  state shown = true
  action done:
    shown = !shown
  action turn:
    wide = !wide
    {command}
  view:
    column:
      button press=turn id="card" width=(wide ? 80 : 40) -exact-layout-transition="200ms ease":
        text "Turn"
      if shown:
        text "Here"
"#
        );
        let (_dir, request) = fixture(&source);
        crate::prepare(&request).map(|page| page.files)
    };
    for (command, waits) in [("motion(\"card\", then=done)", true), ("blur()", false)] {
        let files = publish(command).unwrap();
        let page = files.iter().find(|(name, _)| name.ends_with("index.html"));
        let page = String::from_utf8_lossy(&page.unwrap().1);
        for part in ["getAnimations().some(", "._move"] {
            assert_eq!(page.contains(part), waits, "{command}: {part}");
        }
        assert!(files.iter().all(|(name, _)| !name.ends_with(".wasm")));
    }
    let Err(again) = publish("motion(\"card\", then=turn)") else {
        panic!("an action that repeats itself")
    };
    let again = format!("{again:?}");
    assert!(again.contains("`keyframes` with `infinite`"), "{again}");
}

#[test]
fn boxes_with_the_same_layout_timing_share_it() {
    let source = r#"style Slide:
  -exact-layout-transition="1s ease, 240ms cubic-bezier(0, 0, 0.58, 1) 45ms"
component App:
  state shown = true
  state glide = true
  action toggle:
    shown = !shown
  view:
    column:
      button "Toggle" press=toggle
      text "Class" class=Slide width=(shown ? 100 : 40)
      text "Same" -exact-layout-transition="240ms cubic-bezier(0, 0, 0.58, 1) 45ms"
      text "Choice" -exact-layout-transition=(glide ? "-exact-spring(560, 45, 1)" : "none")
      text "Off" -exact-layout-transition="0s"
"#;
    let (_dir, mut request) = fixture(source);
    request.development = false;
    let page = crate::prepare(&request).unwrap();
    assert!(page.warnings.is_empty(), "{:?}", page.warnings);
    let html = std::str::from_utf8(&page.files["index.html"]).unwrap();
    assert_eq!(html.matches("[240,45,'cubic-bezier(").count(), 1);
    assert_eq!(html.matches(",0,'linear(0,").count(), 1);
    for (mark, uses) in [("0", 2), ("1", 1)] {
        let mark = format!(r#"data-exact-move="{mark}""#);
        assert_eq!(html.matches(&mark).count(), uses, "{mark}");
    }
}

#[test]
fn a_dialog_or_a_popover_warns_that_it_moves_immediately() {
    for (open, panel) in [
        ("showModal", r#"dialog id="panel" aria-label="Panel""#),
        ("showPopover", r#"box id="panel" popover="auto""#),
    ] {
        let source = format!(
            r#"component App:
  state wide = false
  action open:
    wide = true
    {open}("panel")
  view:
    column:
      button "Open" press=open
      {panel} width=(wide ? 300 : 200) {LAYOUT}="1s ease 77ms":
        box {LAYOUT}="1s ease"
"#
        );
        let (_dir, request) = fixture(&source);
        let check = crate::check_source(&request.app.join("app.contract"), &source);
        let page = crate::prepare(&request).unwrap();
        for findings in [check, page.warnings] {
            assert_eq!(findings.len(), 1, "{findings:?}");
            assert_eq!(findings[0].id, "web.motion-ignored");
            let range = findings[0].range.as_ref().unwrap();
            assert_eq!(range.start, source.find(LAYOUT).unwrap());
        }
        let html = std::str::from_utf8(&page.files["index.html"]).unwrap();
        assert!(html.contains("[[1000,0,'"), "{html}");
        assert!(!html.contains("[1000,77,"), "{html}");
    }
}

#[test]
fn a_layout_style_that_dialogs_share_warns_once() {
    let source = format!(
        r#"style Slide:
  {LAYOUT}="1s ease"
component App:
  view:
    column:
      dialog id="first" class=Slide aria-label="First"
      box id="second" popover="auto" class=Slide
      dialog id="own" {LAYOUT}="2s ease" aria-label="Own"
      Note(id="third")
      Note(id="fourth")
component Note(id: string):
  view:
    dialog id=id class=Slide aria-label="Note"
"#
    );
    let (_dir, request) = fixture(&source);
    let check = crate::check_source(&request.app.join("app.contract"), &source);
    for findings in [check, crate::prepare(&request).unwrap().warnings] {
        assert!(findings.iter().all(|f| f.id == "web.motion-ignored"));
        let starts = findings.iter().map(|f| f.range.as_ref().unwrap().start);
        let mut starts: Vec<_> = starts.collect();
        starts.sort_unstable();
        let declared: Vec<_> = source.match_indices(LAYOUT).map(|(at, _)| at).collect();
        assert_eq!(starts, declared, "{findings:?}");
    }
}

#[test]
fn a_page_has_the_layout_marks_exactly_when_it_has_the_script() {
    let moving = format!("height=20 {LAYOUT}=\"1s ease\"");
    let pages = [
        ("static", format!("  view:\n    box {moving}"), false),
        (
            "scalar",
            format!(
                r#"  state words = "One"
  action more:
    words = "One, two"
  view:
    column:
      box {moving}
      button "More" press=more
      text words"#
            ),
            true,
        ),
        (
            "live",
            format!(
                r#"  state shown = true
  action toggle:
    shown = !shown
  view:
    column:
      box {moving}
      button "Toggle" press=toggle
      if shown:
        text "Shown""#
            ),
            true,
        ),
    ];
    for (name, body, moves) in pages {
        let source = format!("component App:\n{body}\n");
        for (embedded, file) in [(false, "index.html"), (true, "index.js")] {
            let (_dir, mut request) = fixture(&source);
            request.development = false;
            let mut census = crate::census::Census::default();
            census.embed = embedded.then(Default::default);
            let site = crate::prepare_recorded(&request, &mut census).unwrap();
            let page = std::str::from_utf8(&site.files[file]).unwrap();
            // An embedded page is a string in its module.
            let mark =
                page.contains("data-exact-move=\"0") || page.contains("data-exact-move=\\\"0");
            let script = page.contains("new ResizeObserver(");
            assert_eq!((mark, script), (moves, moves), "{name} {file}");
        }
    }
}

fn refuses_motion(source: &str, name: &str) {
    let (_dir, mut request) = fixture(source);
    request.development = false;
    let check = crate::check_source(&request.app.join("app.contract"), source);
    let result = build_unmeasured(&request);
    assert_eq!(result.exit_code, 1, "{source} {:?}", result.findings);
    assert!(!request.out.exists());
    for findings in [check, result.findings] {
        let error = &findings[0];
        assert_eq!(error.severity, exact_diag::Severity::Error);
        assert!(error.message.contains(name), "{error:?}");
    }
}

fn rejects_invalid_motion(name: &str, bad: &str) {
    let constant = format!(
        r#"keyframes leave:
  to opacity=0
component App:
  view:
    text "Row" {name}="{bad}" + ""
"#
    );
    refuses_motion(&constant, name);
    for value in [
        format!(r#"(shown ? "none" : "{bad}")"#),
        "effect".into(),
        "motion(shown, effect)".into(),
        format!(r#"motion(shown, "{bad}")"#),
    ] {
        let source = format!(
            r#"keyframes leave:
  to opacity=0
fn motion(on: bool, value: string) -> string = on ? value : "none"
component App:
  state shown = true
  state effect = "none"
  action toggle:
    shown = !shown
    effect = "{bad}"
  view:
    column:
      button "Toggle" press=toggle
      if shown:
        text "Row" {name}={value}
"#
        );
        refuses_motion(&source, name);
    }
}

#[test]
fn ignored_motion_rejects_missing_exit_keyframes() {
    refuses_motion(
        r#"component App:
  view:
    text "Row" -exact-exit-animation="absent " + "1s"
"#,
        EXIT,
    );
}

#[test]
fn ignored_motion_rejects_endless_exits() {
    rejects_invalid_motion(EXIT, "leave 1s infinite");
}

#[test]
fn ignored_motion_rejects_invalid_layout_timing() {
    rejects_invalid_motion(LAYOUT, "bogus");
    rejects_invalid_motion(LAYOUT, "-exact-spring(1000000, 0.01, 1)");
}

fn motion_pages(source: &str) -> [(String, bool); 3] {
    [
        "",
        r#" -exact-exit-animation="leave 1s""#,
        r#" -exact-layout-transition="1s ease""#,
    ]
    .map(|declaration| {
        let (_dir, mut request) = fixture(&source.replace("@motion", declaration));
        request.development = false;
        let mut page = crate::prepare(&request).unwrap();
        let html = String::from_utf8(page.files.remove("index.html").unwrap()).unwrap();
        (html, !declaration.is_empty())
    })
}

#[test]
fn ignored_motion_keeps_the_badge_relative_to_the_declaring_column() {
    let pages = motion_pages(
        r#"keyframes leave:
  to opacity=0
component App:
  view:
    column position="relative":
      box height=80
      column#card height=40@motion:
        text "Badge" position="absolute" top=0 left=0
"#,
    );
    for (page, positioned) in pages {
        let card = page
            .split('<')
            .find(|tag| tag.contains(r#"id="card""#))
            .unwrap();
        assert_eq!(card.contains("position:relative;"), positioned, "{page}");
        assert!(page.contains("position:absolute;"), "{page}");
    }
}

#[test]
fn ignored_motion_keeps_the_custom_button_reset() {
    let pages = motion_pages(
        r##"keyframes leave:
  to background-color="#333"
component App:
  view:
    button "Save"@motion
"##,
    );
    for (page, custom) in pages {
        let button = page
            .split('<')
            .find(|tag| tag.starts_with("button "))
            .unwrap();
        assert_eq!(button.contains("appearance:none;"), custom, "{page}");
        assert_eq!(button.contains("appearance:auto;"), !custom, "{page}");
        for reset in ["background:none;", "border:0;", "padding:0;"] {
            assert_eq!(button.contains(reset), custom, "{page}");
        }
    }
}

const FOLD: &str = r#"keyframes fold:
  to scale="0.5 0" opacity=0
component App:
  state shown = true
  action hide:
    shown = false
  view:
    column:
      button "Hide" press=hide
      if shown:
        box -exact-exit-animation="fold 200ms linear"
"#;

#[test]
fn web_scale_exit_overrides_a_uniform_class_exit_without_a_warning() {
    let source = format!(
        "keyframes fade:\n  to opacity=0\nstyle Fade:\n  {EXIT}=\"fade 1s\"\n{}",
        FOLD.replace("box ", "box class=Fade ")
    );
    let (_dir, request) = fixture(&source);
    let check = crate::check_source(&request.app.join("app.contract"), &source);
    for findings in [check, crate::prepare(&request).unwrap().warnings] {
        assert!(findings.is_empty(), "{findings:?}");
    }
}

#[test]
fn seeded_unavailable_exit_warns_only_at_the_affected_binding() {
    let surfaces = [
        r#"video src="/movie.mp4""#,
        r#"canvas surface=world() width=80 height=48 aria-label="World""#,
        r#"iframe src="https://example.com/a" sandbox="" title="Preview""#,
        r#"demo-map width=80 height=48"#,
    ]
    .map(|tag| {
        format!(
            "{}:\n          if shown:\n            {tag}\n",
            FOLD.trim_end()
        )
    });
    for case in surfaces {
        let source = case.replacen(
            "      if shown:",
            &format!("      if shown:\n        box {EXIT}=\"fold 1s\"\n      if shown:"),
            1,
        );
        let (_dir, request) = fixture(&source);
        if source.contains("canvas ") {
            fs::write(request.app.join("app.json"), r#"{"app":{"id":"dev.exact.test","name":"Test"},"worlds":{"world":"exact-game-plant-life"}}"#).unwrap();
        }
        if source.contains("demo-map") {
            fs::write(
                request.app.join("app.json"),
                r#"{"app":{"id":"dev.exact.test","name":"Test"},"modules":["demo-map"]}"#,
            )
            .unwrap();
            fs::create_dir_all(request.app.join("modules/web")).unwrap();
            fs::write(
                request.app.join("modules/web/index.js"),
                "export const abi=1; export const roster={'demo-map':{}};",
            )
            .unwrap();
        }
        let check = crate::check_source(&request.app.join("app.contract"), &source);
        for findings in [check, crate::prepare(&request).unwrap().warnings] {
            assert_eq!(findings.len(), 1, "{findings:?}");
            let note = &findings[0];
            assert_eq!(note.id, "web.motion-ignored");
            assert!(note.message.contains(EXIT));
            let range = note.range.as_ref().unwrap();
            assert!(range.start >= source.rfind(EXIT).unwrap(), "{range:?}");
        }
    }
}

#[test]
fn only_an_exit_that_can_leave_a_copy_adds_the_row_guards() {
    let source = r#"keyframes fold:
  to opacity=0
component App:
  state shown = true
  state ends = 0
  action toggle:
    shown = !shown
  action more:
    ends = ends + 1
  view:
    column:
      button "Toggle" press=toggle
      list listStyle="inset-grouped":
        section:
          row:
            text "First"
          if shown:
            row@row:
              text "Last"
      list virtualized=true listStyle="none" height=144 reachend=more:
        for i in range(shown ? 40 : 39) key=i:
          text i.toString() height=48 max-height=48
      if shown:
        box@box:
          video src="/movie.mp4" aria-label="Movie"
      text "Still"@still
"#;
    let exit = format!(" {EXIT}=\"fold 1s\"");
    let none = format!(" {EXIT}=\"none\"");
    for (at, value, guarded) in [
        ("@row", &exit, true),
        ("@row", &none, false),
        ("@box", &exit, false),
        ("@still", &exit, false),
    ] {
        let source = ["@row", "@box", "@still"]
            .iter()
            .fold(source.to_owned(), |source, mark| {
                source.replace(mark, if *mark == at { value } else { "" })
            });
        let (_dir, mut request) = fixture(&source);
        request.development = false;
        let page = crate::prepare(&request).unwrap();
        let html = std::str::from_utf8(&page.files["index.html"]).unwrap();
        for guard in [
            ":not(:has(>:not([data-exact-leaving])))",
            ":nth-last-child(1 of :not([data-exact-leaving]))",
        ] {
            assert_eq!(html.contains(guard), guarded, "{at}{value}: {guard}");
        }
    }
}

#[test]
fn an_exit_plays_under_every_effect_of_its_parents_without_a_warning() {
    for style in [
        "overflow=\"hidden\" border-radius=12",
        "clip-path=\"inset(4px)\"",
        "opacity=(shown ? 1 : 0.99)",
        "scale=2",
        "backgroundMaterial=\"regular\"",
        "mask-image=\"linear-gradient(#000, transparent)\"",
        "filter=\"blur(4px)\"",
        "backdrop-filter=\"blur(4px)\"",
    ] {
        let framed =
            format!("        column {style}:\n          if shown:\n            box rotate=30");
        let source = FOLD.replace("        box", &framed);
        let (_dir, request) = fixture(&source);
        let findings = crate::check_source(&request.app.join("app.contract"), &source);
        assert!(findings.is_empty(), "{style}: {findings:?}");
    }
}

#[test]
fn shared_exits_check_the_callers_and_slot_fills() {
    let source = r#"keyframes fade:
  to opacity=0
component App:
  state shown = true
  action hide:
    shown = false
  view:
    column:
      button "Hide" press=hide
      scroll height=120:
        column:
          if shown:
            Field(label="Banner"):
              input aria-label="Draft"
            Field(label="Second"):
              text "Second"
            Field(label="Third"):
              text "Third"

component Field:
  props:
    label: string
  slot
  view:
    column height=48 -exact-exit-animation="fade 200ms linear both":
      text label
      children
"#;
    let (_dir, request) = fixture(source);
    let path = request.app.join("app.contract");
    let (raw, _) = contract::compile_path_mapped_with_omissions(&path, false).unwrap();
    assert_eq!(raw.component_defs.len(), 1);
    let plan = crate::plan::Plan::new(&raw);
    let site = plan
        .nodes
        .iter()
        .position(|n| {
            crate::mode::style_binding(&plan, &n, exact_kernel_style::StyleId::ExitAnimation)
                .is_some()
        })
        .unwrap();
    assert_eq!(crate::keyframes::check_exit(&plan, site), Ok(true));
    let bad = source.replace("input aria-label=\"Draft\"", "video src=\"/movie.mp4\"");
    let findings = crate::check_source(&path, &bad);
    assert_eq!(findings.len(), 1, "{findings:?}");
    assert_eq!(findings[0].id, "web.motion-ignored");
    assert_eq!(findings[0].range.as_ref().unwrap().file, "app.contract");
}

#[test]
fn identical_exits_share_their_keyframes() {
    let source = format!("{FOLD}        text \"Next\" {EXIT}=\"fold 200ms linear\"\n");
    let (_dir, mut request) = fixture(&source);
    request.development = false;
    let page = crate::prepare(&request).unwrap();
    let html = std::str::from_utf8(&page.files["index.html"]).unwrap();
    assert_eq!(html.matches("0.5 0").count(), 1);
}

#[test]
fn seeded_gesture_handlers_need_a_gesture_on_the_same_element() {
    for (event, gesture) in [
        ("dblclick", "tap(taps=2)"),
        ("longpress", "long-press"),
        ("swipeleft", "swipe(left)"),
        ("swiperight", "swipe(right)"),
        ("detentrelease", "detents(translate, 0, 200)"),
    ] {
        let values = match event {
            "detentrelease" => "(target: number, velocity: number)",
            _ => "",
        };
        let source = |attrs: &str| {
            format!(
                r#"component App:
  state count = 0
  action tap:
    count = 0
  action hit{values}:
    count = count + 1
  view:
    column gesture="tap(taps=2)":
      button "Hold" press=tap {attrs}testId="target"
      text `${{count}}`
"#
            )
        };
        let bare = source(&format!("{event}=hit "));
        let (_dir, request) = fixture(&bare);
        let check = crate::check_source(&request.app.join("app.contract"), &bare);
        let built = build_unmeasured(&request);
        assert_eq!(built.exit_code, 1, "{event} {:?}", built.findings);
        assert!(!request.out.exists());
        for findings in [check, built.findings] {
            assert_eq!(findings.len(), 1, "{findings:?}");
            let error = &findings[0];
            assert_eq!(error.id, "web.static-required");
            assert!(error.message.contains(&format!("`{event}`")), "{error:?}");
            let range = error.range.as_ref().unwrap();
            assert!(bare[range.start..range.end].contains(event), "{error:?}");
            assert!(error.fixes[0].title.contains(gesture), "{error:?}");
        }
        let fixed = source(&format!("gesture=\"{gesture}\" {event}=hit "));
        let findings = crate::check_source(&request.app.join("app.contract"), &fixed);
        assert!(findings.is_empty(), "{event} {findings:?}");
    }
}

#[test]
fn a_gesture_handler_in_an_arm_the_web_never_shows_is_accepted() {
    let source = |held: &str, shown: &str| {
        format!(
            r#"type Window = {{ arrangementAvailable: bool }}
component App:
  resource window = exactViewport() as shape Window
  state count = 0
  action hit:
    count = count + 1
  view:
    column:
      if window.arrangementAvailable:
        button "Arrange" {held}=hit
      else:
        button "Count" {shown}=hit
      text `${{count}}`
"#
        )
    };
    let (_dir, request) = fixture(&source(r#"gesture="long-press" longpress"#, "press"));
    let entry = request.app.join("app.contract");
    let shown = crate::check_source(&entry, &source("press", "longpress"));
    assert_eq!(shown.len(), 1, "{shown:?}");
    assert!(shown[0].message.contains("`longpress`"), "{shown:?}");
    let hidden = crate::check_source(&entry, &source("longpress", "press"));
    assert!(hidden.is_empty(), "{hidden:?}");
    let page = crate::prepare(&request).unwrap();
    assert!(!page.files.keys().any(|file| file.starts_with("motion.")));
}

#[test]
fn seeded_transform_geometry_needs_a_drag_handle() {
    let source = |attrs: &str| {
        format!(
            r#"component App:
  state width = 0
  state x = 0
  action measure(bw: number, bh: number, pw: number, ph: number):
    width = bw
  action place(px: number, py: number, scale: number, vx: number, vy: number, vscale: number):
    x = px
  view:
    column width=200 height=200 overflow="hidden":
      column id="photo" width="100%" height="100%" box-sizing="border-box" translate=`${{x}}px 0px`:
        column {attrs}transformgeometry=measure transformrelease=place width="100%" height="100%":
          text `${{width}}`
"#
        )
    };
    let findings = |attrs: &str| {
        let source = source(attrs);
        let (_dir, request) = fixture(&source);
        crate::check_source(&request.app.join("app.contract"), &source)
    };
    // The gesture sends the release, but nothing measures the box.
    for attrs in ["", "gesture=\"photo-transform()\" "] {
        let findings = findings(attrs);
        assert_eq!(findings.len(), 1, "{findings:?}");
        let error = &findings[0];
        assert!(error.message.contains("`transformgeometry`"), "{error:?}");
        assert!(
            error.fixes[0].title.contains("transformDragFor"),
            "{error:?}"
        );
    }
    let both = findings(r#"transformDragFor="photo" gesture="photo-transform()" "#);
    assert_eq!(both.len(), 1, "{both:?}");
    assert!(both[0].message.contains("transformrelease"), "{both:?}");
    let handle = findings("transformDragFor=\"photo\" ");
    assert!(handle.is_empty(), "{handle:?}");
}

#[test]
fn seeded_gesture_key_is_distinct_from_an_ordinary_data_value() {
    let source = r#"component App:
  state count = 0
  action hit:
    count = count + 1
  view:
    column:
      button "Count" data-title="exact-gesture" press=hit
      text count.toString()
"#;
    let (_dir, request) = fixture(source);
    fs::write(
        request.app.join("app.json"),
        r#"{"name":"Test","app":{"id":"dev.exact.test","name":"Test"},"data":["title"]}"#,
    )
    .unwrap();
    let entry = request.app.join("app.contract");
    let missing = source.replace("press=hit", "longpress=hit dblclick=hit");
    let errors = crate::check_source(&entry, &missing);
    assert_eq!(errors.len(), 2, "{errors:?}");
    for event in ["longpress", "dblclick"] {
        assert!(
            errors.iter().any(|e| e.message.contains(event)),
            "{errors:?}"
        );
    }
    let fixed = missing.replace(
        "longpress=hit",
        r#"gesture=(count > 0 ? "long-press; tap(taps=2)" : "tap(taps=2); long-press") longpress=hit"#,
    );
    let errors = crate::check_source(&entry, &fixed);
    assert!(errors.is_empty(), "{errors:?}");
    let page = crate::prepare(&request).unwrap();
    assert!(!page.files.keys().any(|file| file.starts_with("motion.")));
}

#[test]
fn a_dialog_or_popover_plays_its_exit_in_place_without_a_warning() {
    let head = "keyframes fade:\n  to opacity=0\ncomponent App:\n  state plays = true\n  action still:\n    plays = false\n  view:\n    column scale=2:\n      button \"Still\" press=still\n";
    let exits = format!(r#"{EXIT}=(plays ? "fade 100ms, fade 200ms 50ms" : "none")"#);
    let place = "      if plays:\n        column:\n          ";
    for (element, rule) in [
        (
            r#"dialog id="panel" aria-label="Panel""#,
            "[data-exact-closing=play]::backdrop{animation:exact-dim 0.25s both!important}",
        ),
        (
            r#"box id="tip" popover="auto""#,
            "[data-exact-closing=play]:not(:popover-open){",
        ),
    ] {
        let source = format!("{head}{place}{element} {exits}:\n            text \"Shown\"\n");
        let (_dir, request) = fixture(&source);
        let checked = crate::check_source(&request.app.join("app.contract"), &source);
        assert!(checked.is_empty(), "{checked:?}");
        let [(static_page, _), ..] = motion_pages(&source);
        for part in [rule, "@keyframes fade{", "data-exact-exit", "beforetoggle"] {
            let popover_only = part == "beforetoggle" && element.starts_with("dialog");
            assert_eq!(
                static_page.contains(part),
                !popover_only,
                "{element}: {part}"
            );
        }
        // The same element without the exit pays for none of it.
        let (plain, _) = &motion_pages(&source.replace(&exits, ""))[0];
        assert!(
            !plain.contains("exact-exit") && !plain.contains("exact-closing"),
            "{plain}"
        );
    }
}

#[test]
fn only_the_route_that_shows_a_dialog_pays_for_its_exit() {
    let source = format!(
        r#"routes nav:
  home "/" render=build
  about "/about" render=build
keyframes fade:
  to opacity=0
component App:
  view:
    column:
      if top(nav).name == "about":
        dialog id="panel" aria-label="Panel" {EXIT}="fade 200ms":
          text "Shown"
      else:
        text "Home"
"#
    );
    let (_dir, mut request) = fixture(&source);
    request.development = false;
    let page = crate::prepare(&request).unwrap();
    for (file, pays) in [("index.html", false), ("about/index.html", true)] {
        let html = std::str::from_utf8(&page.files[file]).unwrap();
        for part in ["<script", "@keyframes fade", "data-exact-exit"] {
            assert_eq!(html.contains(part), pays, "{file}: {part}");
        }
    }
}

#[test]
fn a_canvas_keeps_its_keyboard_mode_and_check_says_a_phone_ignores_it() {
    for (mode, warns) in [("text", true), ("none", false)] {
        let source = format!(
            r#"component App:
  state last = ""
  action hear(key: string):
    last = key
  view:
    column:
      canvas surface=world() width=80 height=48 aria-label="World" tabindex=0 inputmode="{mode}" keydown=hear
      text last
"#
        );
        let (_dir, request) = fixture(&source);
        let app = r#"{"app":{"id":"dev.exact.test","name":"Test"},"worlds":{"world":"exact-game-plant-life"}}"#;
        fs::write(request.app.join("app.json"), app).unwrap();
        let page = crate::prepare(&request).unwrap();
        let html = std::str::from_utf8(&page.files["index.html"]).unwrap();
        assert!(html.contains(&format!("inputmode=\"{mode}\"")), "{html}");
        let findings = crate::check_source(&request.app.join("app.contract"), &source);
        let ids = findings.iter().map(|f| &*f.id).collect::<Vec<_>>();
        assert_eq!(ids == ["web.canvas-keyboard"], warns, "{findings:?}");
        assert_eq!(ids.is_empty(), !warns, "{findings:?}");
    }
    let source = r#"component App:
  state last = ""
  action hear(key: string):
    last = key
  view:
    column:
      view tabindex=0 inputmode="text" keydown=hear
      text last
"#;
    let (_dir, request) = fixture(source);
    let findings = crate::check_source(&request.app.join("app.contract"), source);
    assert!(
        findings
            .iter()
            .any(|f| f.message.contains("inputMode is not supported on a view")),
        "{findings:?}"
    );
}
