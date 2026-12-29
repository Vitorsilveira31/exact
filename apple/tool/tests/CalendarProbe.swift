import UIKit

func report(_ message: String) -> Never {
  print(message)
  fflush(stdout)
  exit(0)
}

enum Table { case formcontrol, textcolour }
struct ExactSceneTextColour {
  let light: UInt32
  let dark: UInt32
}
enum SceneFlag {
  static let disabled: UInt32 = 1
  static let authoredInert: UInt32 = 2
  static let layoutRtl: UInt32 = 4
}
func languageTag(_ scene: Snapshot, _ id: UInt32) -> String? { scene.language }
enum SceneKind: UInt32 { case box, select, file }
func suggestion(_ scene: Snapshot, _ id: UInt32) -> String {
  scene.history != nil && (id == 7 || id == 11) ? "days" : ""
}
struct ExactSceneFormControl {
  var flags: UInt32
  var min: Float
  var max: Float
  var step: Float = 0
}
struct NativeTarget {
  struct Target {
    let node: UInt32
    let generation: UInt32
    var revision: UInt64
  }
  var target: Target
  let authority: NSObject
}
final class Snapshot {
  struct Header { var revision: UInt64 = 1 }
  var header = Header()
  var authority = NSObject()
  var generation: UInt32 = 1
  var day = ""
  var language: String?
  var blocked = false
  var limits: ExactSceneFormControl?
  var history: [String]?
  var listInert = false
  var kind = SceneKind.box.rawValue
  var hidden: UInt32 = 8
  func displayNone(_ id: UInt32) -> Bool { id == hidden }
  func node(_ id: UInt32) -> Snapshot? {
    (7...10).contains(id) || (history != nil && id >= 11) ? self : nil
  }
  func parent(_ id: UInt32) -> Int64 { id >= 12 ? 11 : id == 7 ? 0 : -1 }
  func children(_ id: UInt32) -> [UInt32] {
    id == 0 ? [7, 11] : history!.indices.map { UInt32($0 + 12) }
  }
  func subtree(_ roots: [UInt32]) -> [UInt32] { roots }
  func option(_ id: UInt32) -> (value: String, name: String?) { (history![Int(id) - 12], nil) }
  var flags: UInt32 = 0
  var ink: ExactSceneTextColour?
  func row<T>(_ id: UInt32, _ table: Table) -> T? {
    table == .textcolour ? ink as? T : limits as? T
  }
  func inert(_ id: UInt32) -> Bool { blocked || (id >= 11 && listInert) }
  func text(_ id: UInt32) -> String { day }
  func name(_ id: UInt32) -> String { "Sample date" }
  func nativeTarget(_ id: UInt32) -> NativeTarget? {
    NativeTarget(
      target: .init(node: id, generation: generation, revision: header.revision),
      authority: authority)
  }
  func acceptsTarget(_ id: UInt32, generation: UInt32) -> Bool {
    node(id) != nil && generation == self.generation && !inert(id)
      && flags & SceneFlag.disabled == 0
  }
}
enum SceneNativeEvent { case controlinput, controlchange, filecancel, fileerror }
func linksFileError() -> Bool { true }
func linksFileCancel() -> Bool { true }
func registerPickedFiles(_ host: SessionView, _ directory: URL, _ paths: [(String, String)]) {}
func isSystemPicker(_ host: SessionView, _ button: UIView) -> Bool { button is SceneFilePicker }
@MainActor final class SessionView {
  var snapshot: Snapshot?
  var views = [UInt32: UIView]()
  var events = [String]()
  var turns = 0
  weak var timeAuthority: NSObject?
  weak var fileAuthority: NSObject?
  var fileRevisions = [UInt64]()
  var announcements = [String]()
  weak var focus: UIView?
  func post(notification: UIAccessibility.Notification, argument: Any?) {
    if notification == .layoutChanged {
      focus = argument as? UIView
      return
    }
    precondition(notification == .announcement)
    announcements.append(argument as! String)
  }
  var acceptedEvents = 2
  var holdActions = false
  var finishAction: ((Bool) -> Void)?
  func postNativeInput(_ target: NativeTarget, _ kind: SceneNativeEvent, value: String) -> Bool {
    precondition(target.target.generation == snapshot?.generation)
    if target.target.node == 9 || target.target.node == 10 {
      precondition(target.target.revision == snapshot?.header.revision)
      precondition(target.authority === timeAuthority)
    }
    if target.target.node == 7, target.target.revision != snapshot?.header.revision {
      report("Stale date revision")
    }
    if target.target.node == 8 {
      precondition(target.authority === fileAuthority)
      fileRevisions.append(target.target.revision)
    }
    events.append(value.isEmpty ? "\(kind)" : "\(kind) \(value)")
    return events.count <= acceptedEvents
  }
  func runPosted(shown: Bool, activation: Bool, completion: ((Bool) -> Void)? = nil) {
    turns += 1
    precondition(
      shown && (events == ["filecancel"] || events == ["fileerror"] || events.count == 2))
    precondition(activation == (events.count == 2))
    if holdActions { finishAction = completion } else { completion?(true) }
  }
}

final class RecordingCalendar: UICalendarView {
  var reloads: [DateComponents] = []
  override func reloadDecorations(forDateComponents dates: [DateComponents], animated: Bool) {
    reloads.append(contentsOf: dates)
    super.reloadDecorations(forDateComponents: dates, animated: animated)
  }
}
final class RecordingSelection: UICalendarSelectionSingleDate {
  var updates = 0
  override func updateSelectableDates() {
    updates += 1
    super.updateSelectableDates()
  }
}

@MainActor final class Delegate: UIResponder, UIApplicationDelegate {
  func application(
    _ app: UIApplication, configurationForConnecting session: UISceneSession,
    options: UIScene.ConnectionOptions
  ) -> UISceneConfiguration {
    let config = UISceneConfiguration(name: nil, sessionRole: session.role)
    config.delegateClass = WindowDelegate.self
    return config
  }
}

@MainActor final class WindowDelegate: UIResponder, UIWindowSceneDelegate {
  var window: UIWindow?
  final class Presenter: UIViewController {
    var refuse = false
    override func present(
      _ panel: UIViewController, animated: Bool, completion: (() -> Void)? = nil
    ) {
      if !refuse { super.present(panel, animated: animated, completion: completion) }
    }
  }
  let owner = Presenter()
  let host = SessionView()
  let scene = Snapshot()
  let picker = SceneDatePicker()
  func scene(
    _ windowScene: UIScene, willConnectTo session: UISceneSession,
    options: UIScene.ConnectionOptions
  ) {
    UIView.setAnimationsEnabled(false)
    let win = UIWindow(windowScene: windowScene as! UIWindowScene)
    window = win
    win.rootViewController = owner
    owner.view.backgroundColor = .white
    win.makeKeyAndVisible()
    host.snapshot = scene
    picker.tag = 7
    host.views[7] = picker
    owner.view.addSubview(picker)
    picker.frame = CGRect(x: 24, y: 90, width: 192, height: 44)
    Task { await run() }
  }
  func wait(_ condition: () -> Bool) async {
    let deadline = Date().addingTimeInterval(10)
    while !condition() && Date() < deadline { try? await Task.sleep(nanoseconds: 50_000_000) }
    precondition(condition())
  }
  func open() async -> UICalendarSelectionSingleDate {
    await wait { self.owner.presentedViewController == nil }
    picker.sendActions(for: .primaryActionTriggered)
    await wait {
      self.owner.presentedViewController?.view.window != nil
        && self.owner.presentedViewController?.isBeingPresented == false
    }
    let calendar = owner.presentedViewController!.view as! UICalendarView
    // The six rows of dots make a decorated calendar taller than half the screen.
    if scene.history == nil && calendar.bounds.height > owner.view.bounds.height / 2
      || calendar.convert(calendar.bounds, to: picker).intersects(picker.bounds)
    {
      report("The calendar covers the page")
    }
    precondition(calendar.calendar.identifier == .gregorian && calendar.timeZone == .current)
    return calendar.selectionBehavior as! UICalendarSelectionSingleDate
  }
  func cancel() async {
    let panel = owner.presentedViewController!
    let presentation = panel.presentationController!
    panel.dismiss(animated: false)
    await wait { self.owner.presentedViewController == nil }
    // Programmatic dismissal does not send the interactive dismissal callback.
    presentation.delegate?.presentationControllerDidDismiss?(presentation)
  }
  func update(_ day: String) {
    scene.day = day
    picker.apply(host, 7)
  }
  func checkArabic(_ view: UIView, _ locale: Locale?) {
    if locale?.language.languageCode?.identifier != "ar" { report("Wrong picker language") }
    if view.effectiveUserInterfaceLayoutDirection != .rightToLeft {
      report("Wrong picker direction")
    }
    if #available(iOS 17, *), view.traitCollection.layoutDirection != .rightToLeft {
      report("Wrong picker direction")
    }
  }
  func checkTime() async {
    let time = SceneTimePicker()
    time.frame = picker.frame
    time.tag = 9
    host.views[9] = time
    owner.view.addSubview(time)
    host.events.removeAll()
    scene.limits = nil
    func update(_ text: String) {
      scene.day = text
      time.apply(host, UInt32(time.tag))
      time.layoutIfNeeded()
    }
    func empty() {
      precondition(time.window != nil && !time.isHidden && time.configuration?.image != nil)
      precondition(time.configuration?.title == nil && time.titleLabel?.window == nil)
      precondition(time.accessibilityLabel == "Sample date" && time.accessibilityValue == nil)
    }
    func openTime() async -> UIDatePicker {
      await wait { self.owner.presentedViewController == nil }
      host.timeAuthority = scene.authority
      time.sendActions(for: .primaryActionTriggered)
      await wait {
        self.owner.presentedViewController?.view.window != nil
          && self.owner.presentedViewController?.isBeingPresented == false
      }
      let panel = owner.presentedViewController as! UINavigationController
      let page = panel.topViewController!
      let wheel = page.view as! UIDatePicker
      precondition(wheel.datePickerMode == .time && wheel.preferredDatePickerStyle == .wheels)
      precondition(wheel.calendar.identifier == .gregorian && wheel.timeZone == .gmt)
      precondition(
        !panel.isNavigationBarHidden && panel.popoverPresentationController?.sourceView === time)
      precondition(panel.presentationController is UIPopoverPresentationController)
      precondition(
        page.navigationItem.leftBarButtonItem == nil
          && page.navigationItem.rightBarButtonItem != nil)
      return wheel
    }
    func turn(_ wheel: UIDatePicker) {
      wheel.sendActions(for: .valueChanged)
    }
    update("")
    empty()
    owner.refuse = true
    host.timeAuthority = scene.authority
    time.sendActions(for: .primaryActionTriggered)
    scene.authority = NSObject()
    precondition(host.timeAuthority == nil)
    owner.refuse = false
    let dismissed = await openTime()
    let panel = owner.presentedViewController!
    let presentation = panel.presentationController!
    panel.dismiss(animated: false)
    await wait { self.owner.presentedViewController == nil }
    // Programmatic dismissal does not send the interactive dismissal callback.
    presentation.delegate?.presentationControllerDidDismiss?(presentation)
    scene.authority = NSObject()
    if host.timeAuthority != nil { report("Dismissed time still owns input") }
    empty()
    precondition(host.events.isEmpty)
    func done() {
      let panel = owner.presentedViewController as! UINavigationController
      guard let item = panel.topViewController?.navigationItem.rightBarButtonItem else {
        report("The suggested minute has no Done button")
      }
      UIApplication.shared.sendAction(item.action!, to: item.target, from: item, for: nil)
    }
    let untouched = await openTime()
    let shown = PickerValue.display(untouched.date, .time)!
    done()
    precondition(host.events == ["controlinput " + shown, "controlchange " + shown])
    host.events.removeAll()
    let suggestion = await openTime()
    turn(dismissed)
    precondition(suggestion.minimumDate == nil && suggestion.maximumDate == nil)
    suggestion.setDate(Date(timeIntervalSince1970: 3660), animated: false)
    let minute = PickerValue.display(suggestion.date, .time)!
    scene.header.revision += 3
    scene.authority = NSObject()
    update("")
    precondition(host.events.isEmpty)
    host.holdActions = true
    turn(suggestion)
    turn(suggestion)
    host.holdActions = false
    host.finishAction?(false)
    precondition(host.events == ["controlinput " + minute, "controlchange " + minute])
    empty()
    host.events.removeAll()
    host.acceptedEvents = 0
    turn(suggestion)
    precondition(host.events == ["controlinput " + minute, "controlchange " + minute])
    host.acceptedEvents = 2
    host.events.removeAll()
    scene.header.revision += 1
    update("")
    if owner.presentedViewController == nil || suggestion.window == nil {
      report("An unrelated redraw dismissed the time wheel")
    }
    turn(suggestion)
    if host.events != ["controlinput " + minute, "controlchange " + minute] {
      report("A rejected minute could not be chosen again")
    }
    host.events.removeAll()
    update(minute)
    precondition(suggestion.window != nil)
    done()
    precondition(host.events.isEmpty)
    await wait { self.owner.presentedViewController == nil }
    precondition(time.configuration?.image == nil && time.titleLabel?.window != nil)
    precondition(time.titleLabel?.text == time.configuration?.title)
    precondition(time.accessibilityValue == time.titleLabel?.text)
    update("08:00")
    let retry = await openTime()
    for (minutes, text) in [(45, "08:45"), (0, "08:00"), (45, "08:45")] {
      retry.setDate(Date(timeIntervalSince1970: Double((480 + minutes) * 60)), animated: false)
      turn(retry)
      precondition(host.events == ["controlinput " + text, "controlchange " + text])
      host.events.removeAll()
    }
    await cancel()
    scene.language = "ar"
    scene.flags = SceneFlag.layoutRtl
    update("13:30")
    precondition(time.titleLabel?.text != nil && time.accessibilityValue == time.titleLabel?.text)
    let arabic = await openTime()
    checkArabic(arabic, arabic.locale)
    scene.language = nil
    scene.flags = 0
    update("")
    await wait { self.owner.presentedViewController == nil }
    empty()
    let stale = await openTime()
    scene.generation += 1
    update("")
    let reused = await openTime()
    host.views[9] = nil
    host.views[10] = time
    time.tag = 10
    update("")
    let unbounded = await openTime()
    scene.limits = .init(flags: 24, min: 60, max: 90)
    update("")
    let limited = await openTime()
    precondition((3600...5400).contains(limited.date.timeIntervalSince1970))
    await cancel()
    update("09:30")
    let wheel = await openTime()
    precondition(wheel.minimumDate?.timeIntervalSince1970 == 3600)
    precondition(wheel.maximumDate?.timeIntervalSince1970 == 5400)
    precondition(
      wheel.date.timeIntervalSince1970 == 5400 && time.accessibilityValue == time.titleLabel?.text)
    for old in [arabic, stale, reused, unbounded] { turn(old) }
    wheel.setDate(Date(timeIntervalSince1970: 3660), animated: false)
    precondition(host.events.isEmpty)
    turn(wheel)
    precondition(host.events == ["controlinput 01:01", "controlchange 01:01"])
    host.events.removeAll()
    await cancel()
    let disabled = await openTime()
    time.isEnabled = false
    turn(disabled)
    time.isEnabled = true
    let blocked = await openTime()
    scene.blocked = true
    turn(blocked)
    scene.blocked = false
    let detached = await openTime()
    time.removeFromSuperview()
    turn(detached)
    precondition(host.events.isEmpty)
  }
  func checkDateTime() async {
    let field = SceneDateTimePicker()
    field.frame = picker.frame
    field.tag = 9
    host.views[9] = field
    owner.view.addSubview(field)
    host.events.removeAll()
    // 2027-01-08T23:30 to 2027-01-09T01:00.
    let start = 29_990_850.0 * 60
    scene.limits = .init(flags: 24 | 1410 << 10 | 60 << 21, min: 20826, max: 20827)
    func update(_ text: String) {
      scene.day = text
      field.apply(host, 9)
      field.layoutIfNeeded()
    }
    func open() async -> (UIDatePicker, UIBarButtonItem) {
      await wait { self.owner.presentedViewController == nil }
      host.timeAuthority = scene.authority
      field.sendActions(for: .primaryActionTriggered)
      await wait {
        self.owner.presentedViewController?.view.window != nil
          && self.owner.presentedViewController?.isBeingPresented == false
      }
      let page = (owner.presentedViewController as! UINavigationController).topViewController!
      let panel = page.navigationController!.view!
      if panel.bounds.height > owner.view.bounds.height * 0.7 { report("The sheet leaves space") }
      let picker = page.view.subviews.first { $0 is UIDatePicker } as! UIDatePicker
      precondition(
        picker.datePickerMode == .dateAndTime && picker.preferredDatePickerStyle == .inline)
      precondition(picker.timeZone == .gmt)
      precondition(picker.minimumDate?.timeIntervalSince1970 == start)
      precondition(picker.maximumDate?.timeIntervalSince1970 == start + 5400)
      return (picker, page.navigationItem.rightBarButtonItem!)
    }
    func tap(_ item: UIBarButtonItem) {
      UIApplication.shared.sendAction(item.action!, to: item.target, from: item, for: nil)
    }
    update("")
    precondition(field.configuration?.title == nil && field.configuration?.image != nil)
    let (_, suggestion) = await open()
    tap(suggestion)
    precondition(
      host.events == ["controlinput 2027-01-08T23:30", "controlchange 2027-01-08T23:30"])
    host.events.removeAll()
    update("2027-01-08T23:45")
    let title = field.configuration?.title
    precondition(title?.contains("2027") == true && field.accessibilityValue == title)
    let (_, replaced) = await open()
    update("2027-01-09T00:15")
    await wait { self.owner.presentedViewController == nil }
    tap(replaced)
    precondition(host.events.isEmpty)
    let (picker, done) = await open()
    precondition(picker.date.timeIntervalSince1970 == start + 2700)
    picker.setDate(Date(timeIntervalSince1970: start + 3600), animated: false)
    picker.sendActions(for: .valueChanged)
    tap(done)
    precondition(
      host.events == ["controlinput 2027-01-09T00:30", "controlchange 2027-01-09T00:30"])
    host.events.removeAll()
    field.removeFromSuperview()
    scene.limits = nil
  }
  func checkFiles() async throws {
    scene.day = ".zip"
    let opener = UIButton()
    let wrapper = UIView()
    owner.view.addSubview(wrapper)
    wrapper.addSubview(opener)
    host.views[7] = opener
    scene.kind = SceneKind.file.rawValue
    if !hiddenPicker(scene, 8) { report("Hidden picker exposed") }
    scene.hidden = 0
    if !hiddenPicker(scene, 7) { report("Picker in hidden group exposed") }
    scene.hidden = 8
    let file = SceneFilePicker()
    file.tag = 8
    host.views[8] = file
    owner.view.addSubview(file)
    file.frame = picker.frame
    host.events.removeAll()
    func openFile(from presenter: UIViewController, custom: Bool = false, origin: UInt32 = 7) async
      -> UIDocumentPickerViewController
    {
      await wait { presenter.presentedViewController == nil }
      file.apply(host, 8)
      host.focus = nil
      if custom {
        host.showPicker([(107, 8), (108, origin), (109, scene.generation)])
      } else if #available(iOS 17.4, *) {
        file.performPrimaryAction()
      } else {
        file.sendActions(for: .primaryActionTriggered)
      }
      host.fileAuthority = scene.authority
      await wait { presenter.presentedViewController?.isBeingPresented == false }
      return presenter.presentedViewController as! UIDocumentPickerViewController
    }
    let before = host.turns
    scene.limits = .init(flags: 32, min: 0, max: 0)
    enum Loss: CaseIterable { case session, reuse, page, disabled }
    for loss in Loss.allCases {
      wrapper.addSubview(file)
      let presented = await openFile(from: owner)
      switch loss {
      case .session:
        host.snapshot = nil
        file.removeFromSuperview()
      case .reuse:
        host.views[8] = nil
        file.tag = 9
      case .page:
        wrapper.removeFromSuperview()
      case .disabled:
        scene.flags = SceneFlag.disabled
        file.apply(host, 8)
      }
      await nextTurn()
      if presented.isBeingDismissed { await wait { self.owner.presentedViewController == nil } }
      if owner.presentedViewController != nil { report("Files stayed open after \(loss)") }
      file.documentPickerWasCancelled(presented)
      host.snapshot = scene
      scene.flags = 0
      host.views[8] = file
      file.tag = 8
      owner.view.addSubview(wrapper)
    }
    owner.view.addSubview(file)
    let plain = await openFile(from: owner, custom: true)
    func nextTurn() async {
      await withCheckedContinuation { continuation in
        DispatchQueue.main.async { continuation.resume() }
      }
    }
    file.documentPickerWasCancelled(plain)
    await nextTurn()
    if host.focus != nil { report("Focused before dismissal") }
    plain.dismiss(animated: false)
    await wait { self.host.focus === opener }
    precondition(
      host.events.isEmpty && host.turns == before,
      "Engine turns without a cancel handler = \(host.turns - before)")
    for reason in ["replaced", "removed", "hidden group", "hidden view"] {
      let presented = await openFile(from: owner, custom: true)
      switch reason {
      case "replaced": scene.generation += 1
      case "removed": host.views[7] = nil
      case "hidden group": scene.hidden = 0
      default: wrapper.isHidden = true
      }
      file.documentPickerWasCancelled(presented)
      await withCheckedContinuation { done in
        presented.dismiss(animated: false) { done.resume() }
      }
      await nextTurn()
      if host.focus != nil { report("Focused \(reason) opener") }
      host.views[7] = opener
      wrapper.isHidden = false
      scene.hidden = 8
    }
    rememberPickerMenu(host, 9, 7)
    let menu = await openFile(from: owner, custom: true, origin: 9)
    menu.dismiss(animated: false)
    file.documentPickerWasCancelled(menu)
    await wait { self.host.focus === opener }
    scene.generation += 1
    scene.limits = .init(flags: 64, min: 0, max: 0)
    let covered = await openFile(from: owner)
    scene.blocked = true
    file.isUserInteractionEnabled = false
    if owner.presentedViewController === covered && !covered.isBeingDismissed {
      report("Covered picker stayed open")
    }
    await wait { self.owner.presentedViewController == nil }
    scene.blocked = false
    file.isUserInteractionEnabled = true
    file.documentPickerWasCancelled(covered)
    precondition(host.events.isEmpty && host.turns == before)
    let old = await openFile(from: owner)
    scene.generation += 1
    file.apply(host, 8)
    let current = await openFile(from: owner)
    file.documentPickerWasCancelled(old)
    precondition(host.events.isEmpty)
    scene.header.revision += 1
    current.dismiss(animated: false)
    file.documentPickerWasCancelled(current)
    file.documentPickerWasCancelled(current)
    precondition(host.events == ["filecancel"] && host.turns == before + 1)
    if host.fileRevisions != [scene.header.revision] { report("Stale cancel revision") }
    let stale = await openFile(from: owner)
    scene.generation += 1
    file.documentPickerWasCancelled(stale)
    stale.dismiss(animated: false)
    precondition(host.events == ["filecancel"])

    await wait { self.owner.presentedViewController == nil }
    let sheet = UIViewController()
    sheet.modalPresentationStyle = .pageSheet
    owner.present(sheet, animated: false)
    await wait { sheet.view.window != nil && !sheet.isBeingPresented }
    sheet.view.addSubview(file)
    func reuseBeforeApply() {
      host.views.removeValue(forKey: 8)
      file.removeFromSuperview()
      // Reattach before a new generation can mask a retained request.
      host.views[8] = file
      sheet.view.addSubview(file)
    }
    let removed = await openFile(from: sheet)
    host.events.removeAll()
    reuseBeforeApply()
    file.documentPickerWasCancelled(removed)
    if !host.events.isEmpty { report("Removed input received cancel") }
    await wait { sheet.presentedViewController == nil }
    scene.generation += 1

    let manager = FileManager.default
    let root = manager.temporaryDirectory
    let source = root.appendingPathComponent("fixture.txt")
    let bytes = Data("document".utf8)
    try bytes.write(to: source)
    let directory = root.appendingPathComponent("picked")
    enum Outcome: CaseIterable {
      case delivered, removedDuringCopy, replaced, disabled, inert, refused, inputOnly
      case failed, retry, unhandled, removedDuringFailure, replacedDuringFailure,
        disabledDuringFailure
    }
    for outcome in Outcome.allCases {
      let turns = host.turns
      host.events.removeAll()
      host.fileRevisions.removeAll()
      switch outcome {
      case .refused: host.acceptedEvents = 0
      case .inputOnly: host.acceptedEvents = 1
      default: host.acceptedEvents = 2
      }
      let fails = [
        .failed, .unhandled, .removedDuringFailure, .replacedDuringFailure, .disabledDuringFailure,
      ].contains(
        outcome)
      scene.limits = .init(flags: outcome == .unhandled ? 32 : 32 | 64 | 256, min: 0, max: 0)
      host.announcements.removeAll()
      let active = await openFile(from: sheet, custom: outcome == .delivered)
      if outcome == .delivered {
        file.removeFromSuperview()
        sheet.view.addSubview(file)
      }
      file.documentPicker(removed, didPickDocumentsAt: [source])
      file.documentPickerWasCancelled(removed)
      precondition(sheet.presentedViewController === active && host.events.isEmpty)
      let title = file.currentTitle
      let second = root.appendingPathComponent("private.txt")
      if outcome == .retry { try bytes.write(to: second) }
      let urls = fails || outcome == .retry ? [source, second] : [source]
      file.documentPicker(active, didPickDocumentsAt: urls)
      active.dismiss(animated: false)
      file.documentPicker(active, didPickDocumentsAt: [source])
      file.documentPickerWasCancelled(active)
      // Advance the scene before the copy can return to the main actor.
      scene.header.revision += 3
      scene.authority = NSObject()
      if outcome == .replaced || outcome == .replacedDuringFailure { scene.generation += 1 }
      if outcome == .removedDuringFailure || outcome == .removedDuringCopy { reuseBeforeApply() }
      scene.blocked = outcome == .inert
      scene.flags = outcome == .disabled ? SceneFlag.disabled : 0
      if outcome == .disabledDuringFailure {
        scene.flags = SceneFlag.disabled
        file.apply(host, 8)
        scene.flags = 0
        file.apply(host, 8)
      }
      // The request holds the opening authority until the copy finishes.
      precondition(host.fileAuthority != nil)
      await wait { self.host.fileAuthority == nil }
      if fails {
        if file.currentTitle != title || file.accessibilityLabel != title {
          report("Failed copy changed the label")
        }
        let expected = outcome == .failed ? ["fileerror"] : []
        if host.events != expected || host.turns != turns + expected.count {
          report("Wrong file error delivery")
        }
        precondition(host.fileRevisions == (expected.isEmpty ? [] : [scene.header.revision]))
        let message = CocoaError(.fileReadUnknown).localizedDescription
        precondition(host.announcements == (outcome == .unhandled ? [message] : []))
      } else if [.removedDuringCopy, .replaced, .disabled, .inert].contains(outcome) {
        precondition(host.events.isEmpty && host.turns == turns)
        scene.blocked = false
        scene.flags = 0
      } else {
        if outcome == .delivered { await wait { self.host.focus === opener } }
        precondition(host.turns == turns + host.acceptedEvents)
        let payload = String(host.events[0].dropFirst("controlinput ".count))
        precondition(host.events == ["controlinput " + payload, "controlchange " + payload])
        let revision = scene.header.revision
        if host.fileRevisions != [revision, revision] { report("Stale import revision") }
        let parts = payload.components(separatedBy: "\0")
        precondition(parts.count == 4 * urls.count && parts[0].hasPrefix("app:/tmp/picked/"))
        precondition(parts[1] == source.lastPathComponent && parts[3] == String(bytes.count))
        if host.acceptedEvents > 0 {
          let copy = root.appendingPathComponent(String(parts[0].dropFirst("app:/tmp/".count)))
          let saved = try Data(contentsOf: copy)
          precondition(saved == bytes)
          if outcome == .retry {
            precondition(parts[5] == second.lastPathComponent)
            let retried = try Data(
              contentsOf: copy.deletingLastPathComponent().appendingPathComponent("1"))
            precondition(retried == bytes)
          }
          try manager.removeItem(at: copy.deletingLastPathComponent())
        }
      }
      if outcome == .retry { try manager.removeItem(at: second) }
      await wait { (try? manager.contentsOfDirectory(atPath: directory.path)) == [] }
    }

    // An open picker keeps the count it was opened with. The next one asks for one file.
    host.acceptedEvents = 2
    host.events.removeAll()
    scene.limits = .init(flags: 32, min: 0, max: 0)
    let several = await openFile(from: sheet)
    precondition(several.allowsMultipleSelection)
    scene.limits = .init(flags: 0, min: 0, max: 0)
    file.apply(host, 8)
    file.documentPicker(several, didPickDocumentsAt: [source, source])
    several.dismiss(animated: false)
    scene.authority = NSObject()
    await wait { self.host.fileAuthority == nil }
    let names = host.events.map { $0.components(separatedBy: "\0").filter { $0 == "fixture.txt" } }
    if names.map(\.count) != [2, 2] { report("Lost files picked before the input turned single") }
    let one = await openFile(from: sheet)
    precondition(!one.allowsMultipleSelection)
    host.events.removeAll()
    scene.limits = .init(flags: 32, min: 0, max: 0)
    file.apply(host, 8)
    file.documentPicker(one, didPickDocumentsAt: [source, source])
    one.dismiss(animated: false)
    scene.authority = NSObject()
    await wait { self.host.fileAuthority == nil }
    if !host.events.isEmpty { report("Took two files from a picker for one") }
    sheet.dismiss(animated: false)
  }
  func run() async {
    await wait { self.picker.window != nil }
    if CommandLine.arguments.contains("--multiple-only") {
      await checkMultiple()
      report("Calendar checks passed")
    }
    if CommandLine.arguments.contains("--history-only") {
      await checkHistory()
      report("Calendar checks passed")
    }
    if !CommandLine.arguments.contains("--files-only") {
      await checkCalendar()
      await checkHistory()
      await checkTime()
      await checkDateTime()
    }
    try! await checkFiles()
    report("Calendar checks passed")
  }
  func checkMultiple() async {
    let days = SceneMultipleDates()
    days.tag = 7
    host.views[7] = days
    days.frame = CGRect(x: 10, y: 100, width: 350, height: 360)
    owner.view.addSubview(days)
    func zone(_ name: String) {
      setenv("TZ", name, 1)
      NSTimeZone.resetSystemTimeZone()
      precondition(TimeZone.current.identifier == name)
      NotificationCenter.default.post(name: .NSSystemTimeZoneDidChange, object: nil)
    }
    func selected() -> [String] {
      let selection = days.selectionBehavior as! UICalendarSelectionMultiDate
      let limits = PickerValue(.day, text: "", bounds: scene.limits)
      return selection.selectedDates.compactMap(limits.selectedDay).sorted()
    }
    zone("America/Los_Angeles")
    // These minima are both shown as October 15. Only the second is nine days before it.
    func allowsFifteenth() -> Bool {
      days.apply(host, 7)
      let selection = days.selectionBehavior as! UICalendarSelectionMultiDate
      let date = DateComponents(year: 1582, month: 10, day: 15)
      return selection.delegate?.multiDateSelection?(selection, canSelectDate: date) ?? true
    }
    scene.limits = .init(flags: 64 | 8, min: -141437, max: 0, step: 3)
    if allowsFifteenth() { report("Multiple selection ignored the step") }
    scene.limits?.min = -141436
    if !allowsFifteenth() { report("Multiple selection kept the old step base") }
    scene.limits = nil
    scene.day = "1582-10-15"
    days.apply(host, 7)
    precondition(selected() == [scene.day] && host.events.isEmpty)
    scene.generation += 1
    scene.limits = .init(flags: 64 | 24, min: 20520, max: 20545)
    scene.day = "2026-03-08"
    days.apply(host, 7)
    days.setVisibleDateComponents(DateComponents(year: 2026, month: 4), animated: false)
    scene.day = "2026-03-08,2026-04-02"
    days.apply(host, 7)
    precondition(
      days.visibleDateComponents.month == 4 && selected() == ["2026-03-08", "2026-04-02"])
    let before = days.selectionBehavior
    setenv("EXACT_NEXT_DAY", "1", 1)
    days.apply(host, 7)
    if days.visibleDateComponents.month != 4 || days.selectionBehavior !== before {
      report("Midnight reset the calendar")
    }
    zone("Pacific/Kiritimati")
    await wait { days.timeZone == .current && days.calendar.timeZone == .current }
    precondition(
      days.availableDateRange == PickerValue(.day, text: "", bounds: scene.limits).availableDays)
    if days.visibleDateComponents.month != 4 { report("A time zone change moved the calendar") }
    precondition(selected() == ["2026-03-08", "2026-04-02"])
    scene.day = ""
    days.apply(host, 7)
    precondition(days.visibleDateComponents.month == 4 && selected().isEmpty && host.events.isEmpty)
    let selection = days.selectionBehavior as! UICalendarSelectionMultiDate
    let april = DateComponents(year: 2026, month: 4, day: 2)
    host.acceptedEvents = 0
    selection.setSelectedDates([april], animated: false)
    days.multiDateSelection(selection, didSelectDate: april)
    precondition(host.events == ["controlinput 2026-04-02", "controlchange 2026-04-02"])
    precondition(host.turns == 0)
    if !selected().isEmpty { report("A refused day stayed selected") }
    scene.blocked = true
    days.apply(host, 7)
    precondition(!days.isUserInteractionEnabled)
    // Every revision writes the authored opacity again.
    for _ in 0..<2 { days.alpha = 0.5 }
    if abs(days.alpha - 0.225) > 0.001 { report("Inert calendar lost its dimming") }
    days.alpha = 1
    if !days.isAccessibilityElement { report("Inert calendar exposed its days") }
    precondition(days.accessibilityTraits.contains(.notEnabled))
    if #available(iOS 17.0, *) { precondition(days.automationElements?.isEmpty == true) }
    scene.blocked = false
    days.apply(host, 7)
    precondition(days.alpha == 1 && days.isUserInteractionEnabled)
    // No Gregorian day lies between these limits, which name the days skipped in October 1582.
    let limits = scene.limits
    scene.limits = .init(flags: 64 | 24, min: -141437, max: -141428)
    days.apply(host, 7)
    // The applier enables each node that is neither disabled nor inert.
    days.isUserInteractionEnabled = true
    if days.isUserInteractionEnabled || days.alpha == 1 { report("Empty range stayed active") }
    scene.limits = limits
    days.apply(host, 7)
    precondition(days.alpha == 1 && days.isUserInteractionEnabled)
  }
  func checkHistory() async {
    host.events.removeAll()
    func march(_ day: Int) -> DateComponents { DateComponents(year: 2026, month: 3, day: day) }
    scene.history = ["2026-03-08", "2026-03-12", "2026-03-12", "2026-02-31"]
    scene.limits = .init(flags: 32, min: 0, max: 0)
    update("2026-03-12")
    owner.refuse = true
    autoreleasepool { picker.sendActions(for: .primaryActionTriggered) }
    owner.refuse = false
    func unexpectedChange() -> Set<UInt32> { report("Refused calendar still observes changes") }
    refreshDateSuggestions(host, scene, unexpectedChange())
    let first = await open()
    let days = owner.presentedViewController!.view as! UICalendarView
    func marked(_ calendar: UICalendarView, _ day: Int) -> Bool {
      calendar.delegate?.calendarView?(calendar, decorationFor: march(day)) != nil
    }
    guard marked(days, 8), marked(days, 12), !marked(days, 15) else { report("Wrong dots") }
    func accepts(_ choice: UICalendarSelectionSingleDate, _ day: Int) -> Bool {
      choice.delegate?.dateSelection?(choice, canSelectDate: march(day)) ?? true
    }
    guard accepts(first, 8), !accepts(first, 15) else { report("Wrong allowed dates") }
    first.delegate?.dateSelection(first, didSelectDate: march(8))
    precondition(host.events == ["controlinput 2026-03-08", "controlchange 2026-03-08"])
    host.events.removeAll()
    update("2026-03-08")
    let next = await open()
    let calendar = owner.presentedViewController!.view as! UICalendarView
    let month = calendar.visibleDateComponents
    precondition(month.month == 3 && next.selectedDate?.day == 8)
    scene.history = ["2026-03-08", "2026-03-12", "2026-03-15"]
    scene.header.revision += 1
    refreshDateSuggestions(host, scene, [11])
    guard marked(calendar, 15), marked(calendar, 12), accepts(next, 15)
    else { report("Stale date suggestions") }
    precondition(calendar.visibleDateComponents == month && next.selectedDate?.day == 8)
    precondition(owner.presentedViewController?.view === calendar && host.events.isEmpty)
    calendar.setVisibleDateComponents(DateComponents(year: 2026, month: 4), animated: false)
    scene.history?[1] = "2026-04-02"
    refreshDateSuggestions(host, scene, [13])
    precondition(!marked(calendar, 12) && !accepts(next, 12))
    next.delegate?.dateSelection(next, didSelectDate: march(12))
    precondition(calendar.visibleDateComponents.month == 4 && next.selectedDate?.day == 8)
    precondition(owner.presentedViewController?.view === calendar && host.events.isEmpty)
    scene.limits = nil
    refreshDateSuggestions(host, scene, [7])
    precondition(accepts(next, 12) && !marked(calendar, 12))
    if calendar.visibleDateComponents.month != 4 { report("Lost visible month") }
    precondition(next.selectedDate?.day == 8 && host.events.isEmpty)
    await cancel()

    scene.limits = .init(flags: 8, min: 20520, max: 0, step: 3)
    update("2026-03-08")
    let suggested = await open()
    guard accepts(suggested, 8), !accepts(suggested, 15), accepts(suggested, 11)
    else { report("Suggestions ignored the step") }
    await cancel()
    scene.history = []
    scene.limits = .init(flags: 32, min: 0, max: 0)
    update("2026-03-08")
    let empty = await open()
    precondition(!accepts(empty, 8) && host.events.isEmpty)
    await cancel()

    scene.history = ["2026-03-08"]
    let recorder = RecordingCalendar()
    let value = PickerValue(.day, text: scene.day, bounds: scene.limits)
    recorder.availableDateRange = value.calendar.dateInterval(of: .month, for: value.chosen)!
    let delegate = dateSuggestions(picker, recorder, 7, value)!
    let choice = RecordingSelection(delegate: delegate)
    recorder.selectionBehavior = choice
    let updates = choice.updates
    scene.history?.append(contentsOf: ["2026-02-31", "2026-03-09 ", "2026-04-02"])
    refreshDateSuggestions(host, scene, [11])
    if !recorder.reloads.isEmpty || choice.updates != updates { report("Refreshed unusable dates") }
    scene.history?.append("2026-03-15")
    refreshDateSuggestions(host, scene, [11])
    if recorder.reloads != [march(15)] { report("Missing decoration reload") }
    if choice.updates == updates { report("Missing availability update") }
    scene.listInert = true
    refreshDateSuggestions(host, scene, [11])
    if marked(recorder, 15) || accepts(choice, 15) { report("Inert list still offers a day") }
    scene.listInert = false
    refreshDateSuggestions(host, scene, [11])
    precondition(marked(recorder, 15) && accepts(choice, 15) && host.events.isEmpty)
    endDateSuggestions(picker)
    scene.limits = nil
    scene.history = nil
  }
  func checkCalendar() async {
    let cal = Calendar(identifier: .gregorian)
    let now = Date()
    let today = cal.dateComponents([.year, .month, .day], from: now)
    let label = PickerValue.display(now, .day)!
    update("")
    precondition(picker.configuration?.title == nil && picker.accessibilityValue == nil)
    let first = await open()
    precondition(picker.accessibilityLabel == "Sample date" && picker.configuration?.image != nil)
    if first.selectedDate != nil { report("Unexpected selected day") }
    await cancel()
    picker.dateSelection(first, didSelectDate: today)
    precondition(host.events.isEmpty)
    scene.language = "ar"
    scene.flags = SceneFlag.layoutRtl
    update("2024-02-29")
    _ = await open()
    let calendar = owner.presentedViewController!.view as! UICalendarView
    checkArabic(calendar, calendar.locale)
    await cancel()
    scene.language = nil
    scene.flags = 0
    update("2024-02-29")
    precondition(picker.configuration?.image == nil && picker.configuration?.title != nil)
    precondition(picker.accessibilityValue == picker.configuration?.title)
    let title = picker.configuration?.title
    picker.overrideUserInterfaceStyle = .light
    await wait { self.picker.traitCollection.userInterfaceStyle == .light }
    scene.ink = .init(light: 0x1122_3300, dark: 0x1122_3301)
    update("2024-02-29")
    let prior = await open()
    precondition(prior.selectedDate?.day == 29)
    if picker.configuration != .plain() { report("Transparent date painted its button") }
    precondition(picker.accessibilityLabel == "Sample date" && picker.accessibilityValue == title)
    picker.overrideUserInterfaceStyle = .dark
    await wait { self.picker.traitCollection.userInterfaceStyle == .dark }
    precondition(picker.configuration?.title == title)
    picker.overrideUserInterfaceStyle = .light
    await wait { self.picker.traitCollection.userInterfaceStyle == .light }
    update("")
    precondition(picker.configuration == .plain() && picker.accessibilityValue == nil)
    scene.ink = nil
    picker.overrideUserInterfaceStyle = .unspecified
    update("")
    await wait { self.owner.presentedViewController == nil }
    let detached = await open()
    precondition(detached.selectedDate == nil && picker.configuration?.title == nil)
    precondition(picker.accessibilityValue == nil && picker.configuration?.image != nil)
    picker.removeFromSuperview()
    await wait { self.owner.presentedViewController == nil }
    owner.view.addSubview(picker)
    picker.dateSelection(detached, didSelectDate: today)
    let second = await open()
    precondition(second.selectedDate == nil)
    picker.dateSelection(prior, didSelectDate: today)
    precondition(host.events.isEmpty)
    scene.header.revision += 1
    picker.dateSelection(second, didSelectDate: today)
    picker.dateSelection(second, didSelectDate: today)
    precondition(host.events == ["controlinput " + label, "controlchange " + label])
    host.events.removeAll()
    let stale = await open()
    scene.generation += 1
    picker.dateSelection(stale, didSelectDate: today)
    precondition(host.events.isEmpty)
    let blocked = await open()
    scene.blocked = true
    picker.dateSelection(blocked, didSelectDate: today)
    scene.blocked = false
    let disabled = await open()
    picker.isEnabled = false
    await wait { self.owner.presentedViewController == nil }
    picker.dateSelection(disabled, didSelectDate: today)
    picker.isEnabled = true
    let locked = await open()
    scene.flags = SceneFlag.disabled
    picker.apply(host, 7)
    await wait { self.owner.presentedViewController == nil }
    picker.dateSelection(locked, didSelectDate: today)
    precondition(host.events.isEmpty)
    scene.flags = 0
    let replaced = await open()
    host.views.removeAll()
    picker.dateSelection(replaced, didSelectDate: today)
    host.views[7] = picker
    precondition(host.events.isEmpty)
    let earlier = await open()
    scene.limits = .init(flags: 24, min: 19723, max: 19723)
    update("")
    await wait { self.owner.presentedViewController == nil }
    picker.dateSelection(earlier, didSelectDate: DateComponents(year: 2024, month: 1, day: 1))
    let limited = await open()
    precondition(limited.selectedDate == nil)
    picker.dateSelection(limited, didSelectDate: DateComponents(year: 2024, month: 1, day: 2))
    precondition(host.events.isEmpty)
    let exact = await open()
    picker.dateSelection(exact, didSelectDate: DateComponents(year: 2024, month: 1, day: 1))
    precondition(host.events == ["controlinput 2024-01-01", "controlchange 2024-01-01"])
    host.events.removeAll()
    await wait { self.owner.presentedViewController == nil }
    scene.limits = .init(flags: 24, min: 19753, max: 19756, step: 3)
    update("2024-02-01")
    let offStep = await open()
    precondition(offStep.selectedDate == nil && host.events.isEmpty)
    await cancel()
    update("2024-01-31")
    let stepped = await open()
    for day in [1, 2, 4, 3] {
      let date = DateComponents(year: 2024, month: 2, day: day)
      let enabled = stepped.delegate?.dateSelection?(stepped, canSelectDate: date) ?? true
      if enabled != (day == 3) { report("Wrong step on February \(day)") }
      if enabled {
        stepped.delegate?.dateSelection(stepped, didSelectDate: date)
      }
    }
    precondition(host.events == ["controlinput 2024-02-03", "controlchange 2024-02-03"])
    host.events.removeAll()
    await wait { self.owner.presentedViewController == nil }
    scene.limits = .init(flags: 24, min: -141437, max: -141428)
    update("1582-10-10")
    picker.sendActions(for: .primaryActionTriggered)
    precondition(owner.presentedViewController == nil && host.events.isEmpty)
    scene.limits = nil
    for (year, month) in [(1582, 10), (1582, 11), (1583, 3)] {
      scene.language = month == 11 ? "en-GB" : nil
      let day = String(format: "%04d-%02d-15", year, month)
      update(day)
      let saved = await open()
      let days = owner.presentedViewController!.view as! UICalendarView
      precondition(
        days.visibleDateComponents.year == year && days.visibleDateComponents.month == month)
      precondition(days.calendar.firstWeekday == Calendar.current.firstWeekday)
      precondition(saved.selectedDate?.day == 15 && host.events.isEmpty)
      await cancel()
    }
    update("1582-10-10")
    let cutover = await open()
    precondition(cutover.selectedDate == nil)
    picker.dateSelection(cutover, didSelectDate: DateComponents(year: 1582, month: 10, day: 15))
    precondition(host.events == ["controlinput 1582-10-15", "controlchange 1582-10-15"])
    scene.limits = .init(flags: 8, min: 1_100_000, max: 0)
    update("9999-12-31")
    let far = await open()
    precondition(far.selectedDate?.year == 9999)
    await cancel()
  }
}
UIApplicationMain(CommandLine.argc, CommandLine.unsafeArgv, nil, NSStringFromClass(Delegate.self))
