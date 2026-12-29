use exact_apple_tool::{build, simulator::Simulator, Result};
use std::{
    fs,
    io::{BufRead, BufReader, Write},
    net::{TcpListener, TcpStream},
};

/// The name of a mutation, the changed file, and the words of the check that refuses it.
type Seed = (&'static str, String, &'static str);

/// Mutations of the placement file with the check that refuses each.
fn side_seeds(subject: &str) -> Vec<Seed> {
    vec![
        (
            "any",
            subject.replace(
                "let arrows = Self.direction(side, rect, safe, size)",
                "let arrows = UIPopoverArrowDirection.any",
            ),
            "center 4",
        ),
        (
            "forced",
            subject.replace(
                "let needed = (vertical ? size.height : size.width) + 23",
                "let needed: CGFloat = -10000",
            ),
            "adaptive 3",
        ),
        (
            "frozen",
            subject
                .replace(
                    "place = { [weak self,",
                    "place = { [openingBounds = container.bounds, weak self,",
                )
                .replace("container.bounds.inset(by:", "openingBounds.inset(by:"),
            "narrow window",
        ),
        (
            "clipped",
            subject.replace("        popover.sourceView = nil\n", ""),
            "moved clipped word",
        ),
    ]
}

/// The changed file of each iPad app that a check must refuse.
pub fn placement_seeds(read: impl Fn(&str) -> String) -> Vec<(&'static str, Seed)> {
    let (side, named) = ("PopoverSide.swift", "PopoverAnchor.swift");
    let sides = side_seeds(&read(side)).into_iter().map(|seed| (side, seed));
    let boxes = named_box_seeds(&read(named)).into_iter();
    let file = "PopoverRect.swift";
    let rect = read(file);
    let rects = [
        (
            "bounds",
            rect.replace("local.offsetBy(dx: bounds.minX, dy: bounds.minY)", "bounds"),
            "word bounds",
        ),
        (
            "once",
            rect.replace("shown != popover.sourceRect", "false"),
            "resized sidebar",
        ),
    ];
    let range = "PopoverRange.swift";
    let fragments = read(range);
    let ranges = [
        (
            "fieldEdit",
            fragments.replace(
                ": UITextField.textDidChangeNotification",
                ": UITextView.textDidChangeNotification",
            ),
            "edit moved field",
        ),
        (
            "editor",
            fragments.replace("local.intersection(view.bounds)", "view.bounds"),
            "second occurrence",
        ),
        (
            "first",
            fragments
                .replace("offset: start)", "offset: 2)")
                .replace("offset: end)", "offset: 4)")
                .replace("== start,", "== 2,")
                .replace("== end,", "== 4,"),
            "second occurrence",
        ),
    ];
    sides
        .chain(ranges.into_iter().map(|seed| (range, seed)))
        .chain(boxes.map(|seed| (named, seed)))
        .chain(rects.into_iter().map(|seed| (file, seed)))
        .collect()
}

/// Mutations of the named box's file with the check that refuses each.
fn named_box_seeds(subject: &str) -> Vec<Seed> {
    vec![
        (
            "button",
            subject.replace("part.part == 5", "part.part == 6"),
            "opened at",
        ),
        (
            "unwatched",
            subject.replace(
                "panel.follow(popover, box.view, container)",
                "panel.follow(popover, panel.buttonView ?? box.view, container)",
            ),
            "watched",
        ),
        (
            "stale",
            subject.replace("    panel.follow(popover, box.view, container)\n", ""),
            "revision",
        ),
        (
            "stuck",
            subject.replace("    standsAtBox = false\n    if", "    if"),
            "box gone",
        ),
        (
            "lost",
            subject.replace(
                "      DialogHost.centerPopover(popover, in: container)\n",
                "",
            ),
            "centred",
        ),
        (
            "jump",
            subject.replace(
                "    DispatchQueue.main.async { [weak panel] in panel?.leaveBox() }",
                "    panel.leaveBox()",
            ),
            "closing panel",
        ),
    ]
}

#[test]
#[ignore = "drives two linked release apps on the iOS simulator"]
fn release_apps_open_a_menu_and_a_panel_with_position_area() -> Result<()> {
    let menu = r#"component App:
  state result = "ready"
  action save:
    result = "saved"
  action reset:
    result = "ready"
  view:
    column width="100%" height="100%" align-items="center" justify-content="center":
      button "Actions" popovertarget="actions"
      text result anchor-name="--result"
      column id="actions" popover="auto" role="menu" position-area="right span-bottom":
        button "Save" press=save popovertarget="actions" popovertargetaction="hide"
      button "More" popovertarget="more"
      column id="more" popover="auto" role="menu" position-anchor="--result" position-area="bottom":
        button "Reset" press=reset popovertarget="more" popovertargetaction="hide"
"#;
    // UIKit opens this panel above the word on its own. The press picks the other side.
    let panel = r#"component App:
  state below = false
  action turn:
    below = true
  view:
    column width="100%" height="100%" align-items="center" justify-content="center":
      button "Word" press=turn popovertarget="definition"
      column id="definition" popover="auto" position-area=(below ? "bottom" : "top") width=220 height=140:
        text "Tokyo"
"#;
    let dir = tempfile::tempdir().map_err(|e| e.to_string())?;
    let build = |name: &str, source: &str| {
        let path = dir.path().join(format!("{name}.contract"));
        fs::write(&path, source).map_err(|e| e.to_string())?;
        let options = build::Options {
            simulator: true,
            development: false,
            reference: false,
        };
        build::build_app_core_from(options, name, &path)
    };
    let menu = build("position-menu", menu)?;
    let panel = build("position-panel", panel)?;
    let device = Simulator::named_for_automation(&format!("position-area-{}", std::process::id()))?;
    device.install(&menu)?;
    device.install(&panel)?;
    let test = format!(
        r#"import XCTest
final class Observe: XCTestCase {{
  @MainActor func testPositionArea() {{
    continueAfterFailure = false
    let menu = XCUIApplication(bundleIdentifier: "{}")
    menu.launch()
    XCTAssertTrue(menu.buttons["Actions"].waitForExistence(timeout: 10))
    menu.buttons["Actions"].tap()
    XCTAssertTrue(menu.buttons["Save"].waitForExistence(timeout: 10))
    menu.buttons["Save"].tap()
    XCTAssertTrue(menu.staticTexts["saved"].waitForExistence(timeout: 10))
    menu.buttons["More"].tap()
    XCTAssertTrue(menu.buttons["Reset"].waitForExistence(timeout: 10))
    menu.buttons["Reset"].tap()
    XCTAssertTrue(menu.staticTexts["ready"].waitForExistence(timeout: 10))
    let app = XCUIApplication(bundleIdentifier: "{}")
    app.launch()
    let word = app.buttons["Word"]
    XCTAssertTrue(word.waitForExistence(timeout: 10))
    let bottom = word.frame.maxY
    word.tap()
    let panel = app.staticTexts["Tokyo"]
    XCTAssertTrue(panel.waitForExistence(timeout: 10))
    let below = NSPredicate {{ _, _ in panel.frame.minY >= bottom }}
    wait(for: [expectation(for: below, evaluatedWith: nil)], timeout: 10)
  }}
}}"#,
        menu.identifier, panel.identifier
    );
    super::ui::run_xctest(&device, "testPositionArea", &test)
}

#[test]
#[ignore = "drives a linked release app on the iOS simulator"]
fn a_release_app_opens_a_panel_under_its_whole_field() -> Result<()> {
    let source = r#"component App:
  state shown = true
  action drop:
    shown = false
  view:
    column width="100%" height="100%" align-items="center" justify-content="center" gap=20:
      column direction="ltr":
        row anchor-name="--start" width=300 justify-content="space-between":
          text "Start"
          button "Choose start" text-align="center" popovertarget="start"
        column id="start" popover="auto" position-anchor="--start" position-area="block-end" width=160 height=100 align-items="center":
          text "Start calendar"
      column direction="rtl":
        row anchor-name="--end" width=300 justify-content="space-between":
          text "End"
          button "Choose end" text-align="center" popovertarget="end"
        column id="end" popover="auto" position-anchor="--end" position-area="block-end" width=160 height=100 align-items="center":
          text "End calendar"
      row gap=120:
        if shown:
          row anchor-name="--late":
            text "Late"
        button "Open" popovertarget="leaving"
      column id="leaving" popover="auto" position-anchor="--late" position-area="top" width=120 height=100 align-items="center":
        button "Drop" press=drop
"#;
    let dir = tempfile::tempdir().map_err(|e| e.to_string())?;
    let path = dir.path().join("named-box.contract");
    fs::write(&path, source).map_err(|e| e.to_string())?;
    let options = build::Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let app = build::build_app_core_from(options, "named-box", &path)?;
    let device = Simulator::named_for_automation(&format!("named-box-{}", std::process::id()))?;
    device.install(&app)?;
    let test = format!(
        r#"import XCTest
final class Observe: XCTestCase {{
  @MainActor func testNamedBox() {{
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "{}")
    app.launch()
    let open = app.buttons["Open"]
    XCTAssertTrue(open.waitForExistence(timeout: 10))
    func holds(_ label: String, _ test: @escaping () -> Bool) {{
      let met = NSPredicate {{ _, _ in test() }}
      let wait = XCTWaiter.wait(for: [expectation(for: met, evaluatedWith: nil)], timeout: 10)
      XCTAssertEqual(wait, .completed, label)
    }}
    func closePanel(_ content: XCUIElement) {{
      app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.95)).tap()
      XCTAssertTrue(content.waitForNonExistence(timeout: 10))
    }}
    for (name, right) in [("Start", true), ("End", false)] {{
      let (label, choose) = (app.staticTexts[name], app.buttons["Choose " + name.lowercased()])
      let panel = app.staticTexts[name + " calendar"]
      XCTAssertEqual(label.frame.minX < choose.frame.minX, right)
      let field = label.frame.union(choose.frame)
      XCTAssertGreaterThan(abs(field.midX - choose.frame.midX), 60)
      choose.tap()
      XCTAssertTrue(panel.waitForExistence(timeout: 10))
      holds(name) {{ panel.frame.minY >= field.maxY && abs(panel.frame.midX - field.midX) < 2 }}
      closePanel(panel)
    }}
    let (late, drop) = (app.staticTexts["Late"], app.buttons["Drop"])
    let (box, button) = (late.frame, open.frame)
    XCTAssertGreaterThan(abs(box.midX - button.midX), 100)
    open.tap()
    XCTAssertTrue(drop.waitForExistence(timeout: 10))
    holds("over the box") {{ drop.frame.maxY <= box.minY && abs(drop.frame.midX - box.midX) < 30 }}
    drop.tap()
    holds("over the button") {{
      !late.exists && drop.frame.maxY <= open.frame.minY
        && abs(drop.frame.midX - open.frame.midX) < 30
    }}
    closePanel(drop)
  }}
}}"#,
        app.identifier
    );
    super::ui::run_xctest(&device, "testNamedBox", &test)
}

/// A dialog with its own background is laid out in the page's document. Each app starts that
/// document somewhere else: inside the safe area, below a navigation bar, or at the window's edge.
#[test]
#[ignore = "drives four linked release apps on the iOS simulator"]
fn dialogs_keep_their_place_in_every_kind_of_page() -> Result<()> {
    const PAGE: &str = r##"      text "Head"
      column padding-top="PAD":
        for name in ["top", "middle", "bottom", "fill"] key=name:
          button `Open ${name}` commandfor=name command="show-modal"
      text "Foot"
"##;
    // XCTest cannot tap under the status bar, so the buttons stay clear of the edges.
    const DIALOGS: &str = r##"      dialog id="top" aria-label="At the top" position="absolute" top=0 left=0 right=0 margin=0 width="100%" max-width="100%" height="fit-content" background-color="#ffeecc":
        text "Top"
        button "Close top" commandfor="top" command="close" margin-top=160
      dialog id="middle" aria-label="In the middle" position="absolute" inset=0 margin="auto" width=280 height="fit-content" background-color="#ffeecc":
        button "Close middle" commandfor="middle" command="close"
      dialog id="bottom" aria-label="At the bottom" position="absolute" bottom=0 left=0 right=0 margin=0 width="100%" max-width="100%" height="fit-content" background-color="#ffeecc":
        button "Close bottom" commandfor="bottom" command="close" margin-bottom=160
        text "Bottom"
      dialog id="fill" aria-label="Over the page" position="absolute" inset=0 width="100%" height="100%" max-width="100%" max-height="100%" background-color="#ffeecc":
        column height="100%" justify-content="space-between":
          text "First"
          button "Close fill" commandfor="fill" command="close"
          text "Last"
"##;
    let single = |fit: &str| {
        format!(
            "component App:\n  view:\n    main{fit} width=\"100%\" height=\"100%\" display=\"flex\" flex-direction=\"column\" justify-content=\"space-between\":\n{}{DIALOGS}",
            PAGE.replace("PAD", "0px")
        )
    };
    let routed = |header: &str, pad: &str| {
        format!(
            "routes nav:\n  home \"/\" Home\ncomponent App:\n  view:\n    main width=\"100%\" height=\"100%\":\n      outlet\n{DIALOGS}component Home:\n  view:\n    column position=\"absolute\" inset=0 justify-content=\"space-between\"{header}{}",
            PAGE.replace("PAD", pad)
        )
    };
    let bar = ":\n      header:\n        h2 \"Title\"\n";
    let dir = tempfile::tempdir().map_err(|e| e.to_string())?;
    let device = Simulator::named_for_automation(&format!("dialog-places-{}", std::process::id()))?;
    let mut apps = Vec::new();
    for (name, source) in [
        ("dialog-plain", single("")),
        ("dialog-cover", single(" viewport-fit=\"cover\"")),
        ("dialog-bar", routed(bar, "0px")),
        // This page reads its own insets. Its text stays inside the safe area, and its dialogs are
        // laid out in the whole window.
        (
            "dialog-owner",
            routed(":\n", "var(--exact-safe-area-inset-top)"),
        ),
    ] {
        let path = dir.path().join(format!("{name}.contract"));
        fs::write(&path, source).map_err(|e| e.to_string())?;
        let options = build::Options {
            simulator: true,
            development: false,
            reference: false,
        };
        let app = build::build_app_core_from(options, name, &path)?;
        device.install(&app)?;
        apps.push(format!("({name:?}, {:?})", app.identifier));
    }
    let test = format!(
        r#"import XCTest
final class Observe: XCTestCase {{
  @MainActor func testDialogPlaces() {{
    for (name, id) in [{}] {{
      let app = XCUIApplication(bundleIdentifier: id)
      app.launch()
      XCTAssertTrue(app.staticTexts["Head"].waitForExistence(timeout: 10), name)
      let window = app.windows.firstMatch.frame
      var head = app.staticTexts["Head"].frame.minY
      var foot = app.staticTexts["Foot"].frame.maxY
      let bar = app.navigationBars.firstMatch
      switch name {{
      case "dialog-plain": XCTAssertTrue(head > 20 && foot < window.maxY - 20, "\(name) \(head) \(foot)")
      case "dialog-bar": XCTAssertTrue(bar.exists && head >= bar.frame.maxY - 1, "\(name) \(head)")
      case "dialog-owner": (head, foot) = (window.minY, window.maxY)
      default: XCTAssertTrue(head < 1 && foot > window.maxY - 1, "\(name) \(head) \(foot)")
      }}
      let texts = app.staticTexts
      let places: [(String, [(XCUIElement, @MainActor (CGRect) -> CGFloat, CGFloat)])] = [
        ("top", [(texts["Top"], {{ $0.minY }}, head)]),
        ("middle", [(app.buttons["Close middle"], {{ $0.midY }}, (head + foot) / 2)]),
        ("bottom", [(texts["Bottom"], {{ $0.maxY }}, foot)]),
        ("fill", [(texts["First"], {{ $0.minY }}, head), (texts["Last"], {{ $0.maxY }}, foot)]),
      ]
      for (dialog, edges) in places {{
        app.buttons["Open \(dialog)"].tap()
        let close = app.buttons["Close \(dialog)"]
        XCTAssertTrue(close.waitForExistence(timeout: 10), "\(name) \(dialog)")
        for (element, edge, place) in edges {{
          let deadline = Date(timeIntervalSinceNow: 5)
          while abs(edge(element.frame) - place) >= 1 && Date() < deadline {{
            RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.1))
          }}
          XCTAssertEqual(edge(element.frame), place, accuracy: 1, "\(name) \(dialog)")
        }}
        close.tap()
        XCTAssertTrue(close.waitForNonExistence(timeout: 10), "\(name) \(dialog) stays")
      }}
    }}
  }}
}}"#,
        apps.join(", ")
    );
    super::ui::run_xctest(&device, "testDialogPlaces", &test)
}

/// Hold the app's request for rows until the UI test names a change.
fn serve_rows(listener: TcpListener) -> std::io::Result<()> {
    let (mut held, mut answer) = (None, None);
    for socket in listener.incoming() {
        let mut socket = socket?;
        let mut lines = BufReader::new(&socket).lines();
        let request = lines.next().transpose()?.unwrap_or_default();
        while lines.next().transpose()?.is_some_and(|l| !l.is_empty()) {}
        let reply = |socket: &mut TcpStream, body: &str| {
            write!(
                socket,
                "HTTP/1.1 200 OK\r\nContent-Length: {}\r\nContent-Type: application/json\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n{body}",
                body.len()
            )
        };
        match request.split(' ').nth(1) {
            Some("/rows") => held = Some(socket),
            Some("/move") => {
                answer = Some(r#"{"ids":["B","A"]}"#);
                reply(&mut socket, "{}")?;
            }
            Some("/remove") => {
                answer = Some(r#"{"ids":["A"]}"#);
                reply(&mut socket, "{}")?;
            }
            _ => return Err(std::io::Error::other(format!("unexpected {request:?}"))),
        }
        if let (Some(app), Some(body)) = (&mut held, answer) {
            reply(app, body)?;
            (held, answer) = (None, None);
        }
    }
    Ok(())
}

#[test]
#[ignore = "drives a linked release app on the iOS simulator"]
fn a_release_app_keeps_an_open_row_menu_with_its_row() -> Result<()> {
    let listener = TcpListener::bind("127.0.0.1:0").map_err(|e| e.to_string())?;
    let address = listener.local_addr().map_err(|e| e.to_string())?;
    std::thread::spawn(move || serve_rows(listener).unwrap());
    let source = r#"type Rows = {
  ids: string[],
}
source fetchRows() -> Rows:
  url "http://ADDRESS/rows"
component App:
  resource change = fetchRows() as shape Rows else empty()
  state saved = "none"
  derive rows = pending(change) ? ["A", "B"] : change.ids
  action save(id: string):
    saved = `${id} from ${rows.join("")}`
  view:
    column width="100%" height="100%" align-items="center" justify-content="center" gap=12:
      for id in rows key=id:
        row gap=12:
          text id testId=`row-${id}`
          button "More" popovertarget=`menu-${id}` testId=`more-${id}`
          column id=`menu-${id}` popover="auto" role="menu":
            button "Save" press=save(id) popovertarget=`menu-${id}` popovertargetaction="hide"
      text `rows ${rows.join("")}` testId="rows"
      text `saved ${saved}` testId="saved"
"#
    .replace("ADDRESS", &address.to_string());
    let dir = tempfile::tempdir().map_err(|e| e.to_string())?;
    let path = dir.path().join("row-menu.contract");
    fs::write(&path, source).map_err(|e| e.to_string())?;
    let options = build::Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let app = build::build_app_core_from(options, "row-menu", &path)?;
    let device = Simulator::named_for_automation(&format!("row-menu-{}", std::process::id()))?;
    device.install(&app)?;
    let test = format!(
        r#"import XCTest
final class Observe: XCTestCase {{
  @MainActor func testRowMenu() throws {{
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "{}")
    let save = app.buttons["Save"]
    func reads(_ id: String, _ text: String) {{
      let label = app.staticTexts[id]
      let match = NSPredicate {{ _, _ in label.exists && label.label == text }}
      wait(for: [expectation(for: match, evaluatedWith: nil)], timeout: 20)
    }}
    // The rows change only after the menu is open over the old rows.
    func open(thenChange change: String, to rows: String) throws {{
      app.launch()
      XCTAssertTrue(app.buttons["more-B"].waitForExistence(timeout: 20))
      app.buttons["more-B"].tap()
      XCTAssertTrue(save.waitForExistence(timeout: 20))
      reads("rows", "rows AB")
      _ = try Data(contentsOf: URL(string: "http://{address}/\(change)")!)
      reads("rows", rows)
    }}
    try open(thenChange: "move", to: "rows BA")
    save.tap()
    reads("saved", "saved B from BA")
    app.terminate()
    try open(thenChange: "remove", to: "rows A")
    XCTAssertTrue(save.waitForNonExistence(timeout: 20))
    reads("saved", "saved none")
  }}
}}"#,
        app.identifier
    );
    super::ui::run_xctest(&device, "testRowMenu", &test)
}
