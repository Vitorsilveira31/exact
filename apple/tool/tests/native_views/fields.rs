//! Mounted fields, labels and symbols, compared with UIKit's own.
use super::*;

#[cfg(target_os = "macos")]
#[test]
#[ignore = "drives a cancelled and completed Back swipe with live UIKit fields"]
fn duo_keyboard_handoff() -> exact_apple_tool::Result<()> {
    check_native_fixture(
        "duo-lab",
        "../../../apps/duo-lab/app.contract",
        "testKeyboardHandoff",
        include_str!("../navigation/KeyboardHandoff.swift"),
    )
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compares mounted UIKit fields, labels and switches on an owned simulator"]
fn first_layout_matches_native_fields_labels_and_switches() -> exact_apple_tool::Result<()> {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path();
    fs::create_dir_all(app.join("modules/apple")).unwrap();
    fs::write(app.join("app.json"), r#"{"name":"Field","app":{"id":"dev.exact.field","name":"Field"},"host":{"ios":{"minimumOS":"17.0"}},"modules":["field-panel"]}"#).unwrap();
    let source = app.join("app.contract");
    fs::write(&source, include_str!("fields.contract")).unwrap();
    fs::write(app.join("modules/apple/FieldPanel.swift"), r#"import UIKit
let exactModule: ExactModule.Type = FieldModule.self
final class FieldModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    ["field-panel": ExactNativeFactory(for: FieldModule.self) { _, _, events in FieldProbe(events: events) }]
  }
}
final class ReferenceView: UIView {
  var mounted: (() -> Void)?
  override func didMoveToWindow() {
    super.didMoveToWindow()
    if window != nil, let mounted {
      self.mounted = nil
      DispatchQueue.main.async { mounted() }
    }
  }
}
final class FieldProbe: ExactNativeInstance {
  private let child = ReferenceView()
  override var view: UIView { child }
  override init(events: ExactNativeEvents) {
    super.init(events: events)
    child.mounted = { [weak self] in self?.check() }
  }
  private func check() {
    guard let window = child.window else { return }
    window.layoutIfNeeded()
    var fields = [UITextField]()
    var labels = [UILabel]()
    var switches = [CGRect]()
    var failures = [String]()
    func visit(_ view: UIView) {
      if let toggle = view as? UISwitch {
        switches.append(toggle.convert(toggle.bounds, to: child))
        let name = toggle.accessibilityLabel ?? "unnamed"
        let events = toggle.allControlEvents
        if !events.contains(.valueChanged) { failures.append("\(name) lost valueChanged") }
        if events.contains(.touchUpInside) != (name == "Explicit") {
          failures.append("\(name) has the wrong touchUpInside binding")
        }
        return
      }
      if let field = view as? UITextField {
        if field.text == "Towering Peaks" { fields.append(field) }
        return
      }
      if let label = view as? UILabel, label.text == "00000000000000000000" { labels.append(label) }
      view.subviews.forEach(visit)
    }
    visit(window)
    fields.sort { $0.convert($0.bounds, to: window).minY < $1.convert($1.bounds, to: window).minY }
    if fields.count != 3 || labels.count != 1 { failures.append("fields \(fields.count), labels \(labels.count)") }
    for (index, field) in fields.enumerated() {
      let native = UITextField()
      native.borderStyle = .none
      native.font = field.font
      native.text = field.text
      let expected = index == 2 ? 47 : native.intrinsicContentSize.height + (index == 0 ? 32 : 0)
      if abs(field.bounds.height - expected) > 0.5 {
        failures.append("field \(index) height \(field.bounds.height) expected \(expected)")
      }
    }
    if let label = labels.first, abs(label.bounds.height - label.intrinsicContentSize.height) > 0.5 {
      failures.append("field measurement changed a label")
    }
    let pixel = 1 / window.screen.scale
    let fitted = UISwitch().sizeThatFits(.zero)
    switches.sort { $0.minY < $1.minY }
    if switches.count != 2 { failures.append("switches \(switches.count)") }
    for (frame, width) in zip(switches, [fitted.width, 63]) {
      let gap = child.bounds.maxX - frame.maxX
      let expected = 16 + (width - fitted.width) / 2
      if abs(gap - expected) > pixel { failures.append("switch gap \(gap) expected \(expected)") }
    }
    if let first = switches.first, abs(first.minY - child.bounds.maxY - 20) > pixel {
      failures.append("switch top \(first.minY) expected \(child.bounds.maxY + 20)")
    }
    failures += checkDates("first", window, "2026-09-28", "en")
    // Each step changes one input of the date measurements.
    let steps: [(String, String, String, () -> Void)] = [
      ("value", "2026-05-01", "en", { press("later") }),
      ("language", "2026-05-01", "ar", { press("translate") }),
      ("text size", "2026-05-01", "ar", {
        window.traitOverrides.preferredContentSizeCategory = .accessibilityLarge
      }),
      ("locale", "2026-05-01", "ar", {
        UserDefaults.standard.set("de_DE", forKey: "AppleLocale")
        // The system posts this after a person changes the region.
        CFNotificationCenterPostNotification(
          CFNotificationCenterGetDarwinNotifyCenter(),
          CFNotificationName("AppleDatePreferencesChangedNotification" as CFString), nil, nil, true)
      }),
    ]
    func press(_ name: String) {
      func find(_ view: UIView) {
        if view.accessibilityIdentifier == name {
          (view as? UIControl)?.sendActions(for: .touchUpInside)
        }
        view.subviews.forEach(find)
      }
      find(window)
    }
    func run(_ index: Int) {
      guard index < steps.count else {
        let dir = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
        try? (failures.isEmpty ? "visible" : failures.joined(separator: ", ")).write(
          to: dir.appendingPathComponent("result"), atomically: true, encoding: .utf8)
        return
      }
      let (name, day, tongue, change) = steps[index]
      change()
      DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) {
        failures += self.checkDates(name, window, day, tongue)
        if name == "locale", Locale.current.identifier != "de_DE" { failures.append("no locale") }
        run(index + 1)
      }
    }
    run(0)
  }
  private func checkDates(_ step: String, _ window: UIWindow, _ iso: String, _ tongue: String)
    -> [String]
  {
    var failures = [String]()
    var dates = [String: UIButton]()
    var calendars = [CGSize]()
    func visit(_ view: UIView) {
      if view is UICalendarView { return calendars.append(view.bounds.size) }
      if let date = view as? UIButton, let name = date.accessibilityLabel,
        ["Day", "Empty", "Arabic", "Sized", "Spoken", "Narrow"].contains(name)
      {
        dates[name] = date
        return
      }
      view.subviews.forEach(visit)
    }
    visit(window)
    let pixel = 1 / window.screen.scale
    if dates.count != 6 { failures.append("\(step) dates \(dates.keys)") }
    // The calendar of several days keeps its own size.
    if calendars != [CGSize(width: 164, height: 360)] {
      failures.append("\(step) calendars \(calendars)")
    }
    let category = window.traitCollection.preferredContentSizeCategory
    for (name, date) in dates {
      let native = UIButton(type: .system)
      native.traitOverrides.preferredContentSizeCategory = category
      native.updateTraitsIfNeeded()
      let tag = name == "Arabic" ? "ar" : name == "Spoken" ? tongue : nil
      native.semanticContentAttribute =
        name == "Arabic" ? .forceRightToLeft : .forceLeftToRight
      var face = UIButton.Configuration.gray()
      if name == "Empty" {
        face.image = UIImage(systemName: "calendar")
      } else {
        let calendar = Calendar(identifier: .gregorian)
        let parts = iso.split(separator: "-").map { Int($0)! }
        let day = calendar.date(
          from: DateComponents(year: parts[0], month: parts[1], day: parts[2]))!
        face.title = day.formatted(Date.FormatStyle(date: .abbreviated, time: .omitted,
          locale: tag.map { Locale(identifier: $0) } ?? .current, calendar: calendar,
          timeZone: calendar.timeZone))
      }
      native.configuration = face
      // The symbol of an empty button takes the text size of its window.
      child.addSubview(native)
      native.updateTraitsIfNeeded()
      // The narrow column wraps the title, but never inside a word.
      let narrow = name == "Narrow"
      let width = narrow ? date.bounds.width : 4096
      var expected = native.sizeThatFits(CGSize(width: width, height: 4096))
      native.removeFromSuperview()
      if narrow {
        let whole = native.sizeThatFits(CGSize(width: 4096, height: 4096)).width
        if width < 90 || width > whole - 20 || expected.width > width + pixel {
          failures.append("\(step) narrow \(width) of \(whole)")
        }
        expected.width = width
      }
      if name == "Sized" { expected = CGSize(width: 180, height: 60) }
      if date.configuration?.title != face.title || abs(date.bounds.width - expected.width) > pixel
        || abs(date.bounds.height - expected.height) > pixel
      {
        failures.append("\(step) \(name) \(date.bounds.size) \(date.configuration?.title ?? "-") expected \(expected) \(face.title ?? "-")")
      }
    }
    return failures
  }
}
"#).unwrap();
    run_native_panel(&source, "field-metrics")
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compares UIKit default Return with submission, Next and composition"]
fn plain_field_return_releases_only_its_own_keyboard() -> exact_apple_tool::Result<()> {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path();
    fs::create_dir_all(app.join("modules/apple")).unwrap();
    fs::write(
        app.join("app.json"),
        r#"{"name":"Exit","app":{"id":"dev.exact.exit","name":"Exit"},"modules":["exit-panel"]}"#,
    )
    .unwrap();
    let source = app.join("app.contract");
    fs::write(
        &source,
        r#"component App:
  state name = "sample"
  action edit(value: string):
    name = value
  action submit:
    name = "submitted"
  view:
    main:
      column:
        input value=name input=edit enterkeyhint="enter" aria-label="Plain"
        input value=name input=edit enterkeyhint="next" aria-label="Next"
        input value=name input=edit submit=submit aria-label="Send"
        exit-panel width=1 height=1
"#,
    )
    .unwrap();
    fs::write(app.join("modules/apple/ExitPanel.swift"), r#"import UIKit
let exactModule: ExactModule.Type = ExitModule.self
final class ExitModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    ["exit-panel": ExactNativeFactory(for: ExitModule.self) { _, _, events in ExitProbe(events: events) }]
  }
}
final class ExitProbe: ExactNativeInstance {
  private let child = UIView()
  override var view: UIView { child }
  override init(events: ExactNativeEvents) {
    super.init(events: events)
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { [weak self] in self?.check() }
  }
  private func check() {
    guard let window = child.window else { return }
    var fields = [UITextField]()
    func visit(_ view: UIView) {
      if let field = view as? UITextField {
        if field.text == "sample" { fields.append(field) }
        return
      }
      view.subviews.forEach(visit)
    }
    visit(window)
    fields.sort { $0.convert($0.bounds, to: window).minY < $1.convert($1.bounds, to: window).minY }
    var failures = [String]()
    if fields.count == 3 {
      let plain = fields[0], next = fields[1], send = fields[2]
      if !plain.becomeFirstResponder() { failures.append("no focus") }
      plain.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0))
      if plain.markedTextRange == nil { failures.append("no marked text") }
      plain.sendActions(for: .editingDidEndOnExit)
      if !plain.isFirstResponder { failures.append("interrupted composition") }
      plain.unmarkText()
      plain.sendActions(for: .editingDidEndOnExit)
      if plain.isFirstResponder { failures.append("plain Return kept focus") }
      if next.returnKeyType != .next || !next.becomeFirstResponder() { failures.append("no Next") }
      plain.sendActions(for: .editingDidEndOnExit)
      next.sendActions(for: .editingDidEndOnExit)
      if !next.isFirstResponder { failures.append("lost Next focus") }
      if !send.becomeFirstResponder() { failures.append("no submit focus") }
      send.sendActions(for: .editingDidEndOnExit)
      if !send.isFirstResponder { failures.append("overrode submit") }
    } else { failures.append("fields \(fields.count)") }
    let dir = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
    try? (failures.isEmpty ? "visible" : failures.joined(separator: ", ")).write(
      to: dir.appendingPathComponent("result"), atomically: true, encoding: .utf8)
  }
}
"#).unwrap();
    run_native_panel(&source, "field-exit")
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "compares mounted grouped symbols to their UIKit tint scope"]
fn grouped_leading_symbols_follow_their_tint_scope_and_preserve_authored_color(
) -> exact_apple_tool::Result<()> {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path();
    fs::create_dir_all(app.join("modules/apple")).unwrap();
    fs::write(
        app.join("app.json"),
        r#"{"name":"Rows","app":{"id":"dev.exact.rows","name":"Rows"},"modules":["row-panel"]}"#,
    )
    .unwrap();
    let source = app.join("app.contract");
    fs::write(
        &source,
        r##"routes nav:
  home "/":
    first "/first"
    second "/second"
component App:
  state green = false
  action change:
    green = !green
  view:
    main accent-color=(green ? "#118844" : "#8844cc") navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}` navigationSplit="split" position="absolute" inset=0:
            list listStyle="inset-grouped" height=260:
              section:
                link href="/first" min-height=52:
                  image "symbol:sf/book.closed" testId="lead"
                  text "Books"
                  image "symbol:forward-chevron" testId="arrow"
                link href="/second" min-height=52:
                  image "symbol:sf/map" color="#cc4411" testId="explicit"
                  text "Map"
                  image "symbol:forward-chevron"
                link href="/second" min-height=52:
                  image "symbol:sf/map" width=15 height=14 testId="small"
                  text "Small"
            button "Change" press=change testId="change"
            row-panel width=1 height=1
"##,
    )
    .unwrap();
    fs::write(app.join("modules/apple/RowPanel.swift"), r#"import UIKit
let exactModule: ExactModule.Type = RowModule.self
final class RowModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    ["row-panel": ExactNativeFactory(for: RowModule.self) { _, _, events in RowProbe(events: events) }]
  }
}
final class RowProbe: ExactNativeInstance {
  private let child = UIView()
  override var view: UIView { child }
  override init(events: ExactNativeEvents) {
    super.init(events: events)
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.6) { [weak self] in self?.check() }
  }
  private func check(_ phase: Int = 0) {
    guard let window = child.window else { return }
    var button: UIControl?
    var images = [String: UIImageView]()
    func visit(_ view: UIView) {
      if view.accessibilityIdentifier == "change" { button = view as? UIControl }
      if let image = view as? UIImageView, let name = view.accessibilityIdentifier {
        images[name] = image
      }
      view.subviews.forEach(visit)
    }
    visit(window)
    var failures = [String]()
    func matches(_ image: UIImageView, _ r: CGFloat, _ g: CGFloat, _ b: CGFloat) -> Bool {
      var red: CGFloat = 0, green: CGFloat = 0, blue: CGFloat = 0, alpha: CGFloat = 0
      let tint = image.tintColor.resolvedColor(with: image.traitCollection)
      return tint.getRed(&red, green: &green, blue: &blue, alpha: &alpha)
        && abs(red*255-r) < 1 && abs(green*255-g) < 1 && abs(blue*255-b) < 1 && alpha > 0.99
    }
    let lead = phase == 1 ? ("lead", 17, 136, 68) : ("lead", 136, 68, 204)
    for (id, r, g, b) in [lead, ("explicit", 204, 68, 17)] {
      guard let image = images[id], image.image != nil else { failures.append("missing \(id)"); continue }
      if !matches(image, CGFloat(r), CGFloat(g), CGFloat(b)) {
        let actual = image.tintColor.resolvedColor(with: image.traitCollection)
        failures.append("phase \(phase) \(id) got \(actual)")
      }
    }
    let cell = UIListContentConfiguration.cell()
    for (id, name) in [("lead", "book.closed"), ("explicit", "map")] {
      let expected = UIImageView(image: UIImage(systemName: name))
      expected.preferredSymbolConfiguration = cell.imageProperties.preferredSymbolConfiguration
      guard let icon = images[id] else { continue }
      if icon.intrinsicContentSize != expected.intrinsicContentSize || icon.clipsToBounds
        || icon.contentMode != .center
      {
        failures.append("\(id) measured \(icon.intrinsicContentSize), expected \(expected.intrinsicContentSize)")
      }
    }
    if let small = images["small"], let image = small.image {
      let standard = UIImageView(image: UIImage(systemName: "map"))
      if image.size != standard.image?.size || small.intrinsicContentSize != standard.intrinsicContentSize
        || small.contentMode != .scaleAspectFit || small.bounds.size != CGSize(width: 15, height: 14)
      { failures.append("authored symbol frame lost") }
    } else { failures.append("missing small symbol") }
    if let arrow = images["arrow"], arrow.image != nil {
      if matches(arrow, 136, 68, 204) || matches(arrow, 17, 136, 68) {
        failures.append("tinted disclosure")
      }
    } else { failures.append("missing disclosure") }
    if button == nil { failures.append("missing change button") }
    if failures.isEmpty, phase < 2 {
      button?.sendActions(for: .touchUpInside)
      DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) { [weak self] in self?.check(phase + 1) }
      return
    }
    let dir = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
    try? (failures.isEmpty ? "visible" : failures.joined(separator: ", ")).write(
      to: dir.appendingPathComponent("result"), atomically: true, encoding: .utf8)
  }
}
"#).unwrap();
    run_native_panel(&source, "grouped-symbols")
}

#[test]
#[ignore = "taps UIKit's clear button on a plain field in a standalone app"]
fn clear_reading_hatch() -> exact_apple_tool::Result<()> {
    let app = tempfile::tempdir()?;
    let source = app.path().join("app.contract");
    fs::write(&source, include_str!("../hatches/clear.contract"))?;
    fs::write(
        app.path().join("app.json"),
        r#"{"app":{"id":"org.example.reading","name":"Reading"},"hatches":{"clear-reading":["ios"]}}"#,
    )?;
    let guide = include_str!("../../../../docs/site/pages/access-hatches.md");
    let swift = guide
        .split_once("```swift\n")
        .unwrap()
        .1
        .split("```")
        .next()
        .unwrap();
    fs::create_dir_all(app.path().join("modules/apple"))?;
    fs::write(
        app.path().join("modules/apple/MailHatches.swift"),
        swift.replace("MailHatches.self", "checkedModule()")
            + include_str!("../hatches/Restore.swift"),
    )?;
    check_native_fixture(
        "clear-reading",
        source.to_str().unwrap(),
        "testClearReading",
        include_str!("../hatches/ClearReading.swift"),
    )
}

#[test]
#[ignore = "pastes from another process without focusing the feed field"]
fn text_paste_widget() -> exact_apple_tool::Result<()> {
    check_native_fixture(
        "field-widgets",
        "native_views/widgets/app.contract",
        "testPaste",
        concat!(
            include_str!("TextPasteTest.swift"),
            include_str!("widgets/modules/text-paste/ios/PasteTarget.swift")
        ),
    )
}
