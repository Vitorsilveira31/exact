//! The macOS links of an app's windows: page and size, commands, status items and pointer input.

use crate::build::SelectedPlan;
use crate::links::{hooks, optional};
use exact_apple_tool::swift_sources;
use std::fmt::Write;

pub(crate) fn emit_window_page(selected: &SelectedPlan, header: &mut String, swift: &mut String) {
    // An Origin presentation is not a Core or worker session. It has no page entry.
    if !selected.window_page || selected.origin {
        swift.push_str(
            r#"
struct MacWindowPage {
  @inline(__always) func observe(_ host: SessionView) {}
  @inline(__always) func stop() {}
}
@inline(__always) func publishWindowPage(_ host: SessionView) {}
"#,
        );
        return;
    }
    let prefix = selected.mac_prefix();
    let args = "void *, bool, bool, bool, uint16_t";
    writeln!(header, "int32_t {prefix}window_page({args});").unwrap();
    swift.push_str(include_str!("../swift/WindowPage.swift"));
    write!(
        swift,
        r#"
@MainActor func publishWindowPage(_ host: SessionView) {{
  guard !host.retired else {{ return }}
  let page = host.windowPage.sample(host)
  guard let raw = host.session, page != host.windowPage.sent else {{ return }}
  let status = {prefix}window_page(raw, page.focused, page.hidden, page.kept, page.restores)
  if status > 0 {{ host.windowPage.sent = page }}
  if status < 0 {{
    // Retry only the current sample. A later restore supersedes an earlier hide.
    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(8)) {{ [weak host] in
      guard let host, !host.retired, host.windowPage.sample(host) == page else {{ return }}
      publishWindowPage(host)
    }}
  }} else if status == 0 {{
    host.presentRefusal(host.sessionError())
  }} else if !macCoreOffMain {{
    // A key change can arrive inside take() while installing a child window.
    DispatchQueue.main.async {{ [weak host] in host?.take() }}
  }}
}}
"#
    )
    .unwrap();
}

pub(crate) fn emit_window_links(selected: &SelectedPlan, header: &mut String, swift: &mut String) {
    swift_sources!(swift; selected.archive_plan.show_picker && selected.archive_plan.file_picker => [
        include_str!("../swift/PickerCommand.swift")
    ] else r#"struct MacPickerCommand {
  @inline(__always) mutating func consume(_ host: SessionView, _ kind: UInt32, _ arg: UInt32) -> Bool { false }
}
struct MacPickerFocus {
  @inline(__always) func restore(_ host: SessionView?) {}
}
@inline(__always) func rememberPickerMenu(_ host: SessionView?, _ item: UInt32, _ button: () -> (UInt32, UInt32)?) {}
"#);
    swift_sources!(swift; selected.window_commands => [include_str!("../swift/WindowCommands.swift")]
        else "@inline(__always) func applyMacWindowCommand(_ host: SessionView, _ kind: UInt32, _ arg: UInt32) {}\n");
    let retains_window = selected.account.is_some()
        || selected.keep_running
        || selected.status_items
        || selected.accessory;
    // A constant lets a release drop the menu bar an accessory never installs.
    swift_sources!(swift; selected.accessory && selected.archive_plan.development => ["let macAccessory = Bundle.main.object(forInfoDictionaryKey: \"LSUIElement\") as? Bool == true\n"]
        else if selected.accessory { "let macAccessory = true\n" } else { "let macAccessory = false\n" });
    swift_sources!(swift; selected.automatic_activation && selected.archive_plan.development => ["let macAutomatic = Bundle.main.object(forInfoDictionaryKey: \"ExactAutomaticActivation\") as? Bool == true\n"]
        else if selected.automatic_activation { "let macAutomatic = true\n" } else { "let macAutomatic = false\n" });
    swift_sources!(swift; selected.automatic_activation => [include_str!("../swift/AutomaticActivation.swift")]
        else r#"extension ExactMacAppDelegate {
  @inline(__always) func watchMacActivation() {}
  @inline(__always) func updateMacActivation() {}
}
"#);
    swift_sources!(swift; retains_window => [include_str!("../swift/KeptWindow.swift")]
        else r#"struct MacKeptWindow {
  var active: Bool { false }
  var restores: UInt16 { 0 }
}
@inline(__always) func settleMacAccessory(_ host: SessionView) {}
@inline(__always) func hideMacWindowIfKept(_ window: ExactWindow) -> Bool { false }
@inline(__always) func clearMacReopen(_ window: ExactWindow) {}
"#);
    let has_registry = selected.has_window_registry();
    swift_sources!(swift; has_registry && selected.named_windows => [r#"extension ExactWindow {
  override func close() {
    // AppKit detaches the tab before windowWillClose, losing the group that owns the frame.
    (delegate as? MacWindowRegistry)?.saveFrame(of: self)
    super.close()
  }
}
"#]);
    let install = optional(retains_window, "win.delegate = app");
    swift_sources!(swift; has_registry => [r#"func registerAppWindow(_ app: ExactMacAppDelegate, _ win: ExactWindow, sessionId: UInt64 = 1) {
  let reg = (app.windowRegistryStorage as? MacWindowRegistry) ?? MacWindowRegistry()
  reg.appHandle = app.appHandle
  app.windowRegistryStorage = reg
  _ = reg.register(win, sessionId: sessionId)
}
"#] else &format!(r#"@inline(__always) func registerAppWindow(_ app: ExactMacAppDelegate, _ win: ExactWindow, sessionId: UInt64 = 1) {{ {install} }}
"#));
    hooks! { swift, has_registry;
        "applyAppSchemeToRegistry(_ app: ExactMacAppDelegate, _ scheme: UInt8) -> Bool" => [r#"{
  guard let reg = app.windowRegistryStorage as? MacWindowRegistry else { return false }
  reg.applyAppSchemeToAllWindows(scheme)
  return true
}"#], "false";
        "appLiveWindowCount(_ app: ExactMacAppDelegate?) -> Int" =>
            "(app?.windowRegistryStorage as? MacWindowRegistry)?.liveCount ?? 1", "1";
    }

    // A child can save its initial viewport. Defer both the URL and the default route.
    let opens = !selected.worker_engine && !selected.viewport;
    writeln!(swift, "let macWindowOpensAtCreation = {opens}").unwrap();
    let windows = selected.multi_window && !selected.origin;
    if windows && (selected.protocol_handlers || selected.embedded_routes) {
        header.push_str(
            "typedef struct { uint64_t id; const char *opening; } ExactWindowCandidate;\n\
             bool exact_app_protocol_window(void *, const uint8_t *, size_t, const ExactWindowCandidate *, size_t, uint64_t *);\n",
        );
    }
    if windows && selected.protocol_handlers {
        swift.push_str(include_str!("../swift/ProtocolOpens.swift"));
        swift_sources!(header; selected.worker_engine => [
            "int32_t exact_worker_protocol_open(void *, const uint8_t *, size_t, uint64_t *);\n",
            "void *exact_worker_take_protocol(void *, uint64_t *, bool *);\n"
        ]);
        swift_sources!(swift; selected.worker_engine => [r#"extension AppProtocolOpens {
  func send(_ session: UnsafeMutableRawPointer, _ url: String) -> Bool {
    Array(url.utf8).withUnsafeBufferPointer {
      exact_worker_protocol_open(session, $0.baseAddress, $0.count, &waiting) != 0
    }
  }
  func take(_ session: UnsafeMutableRawPointer) -> UnsafeMutableRawPointer? {
    if waiting == 0 { return exact_session_take(session) }
    return exact_worker_take_protocol(session, &waiting, &accepted)
  }
}
"#] else r#"extension AppProtocolOpens {
  func send(_ session: UnsafeMutableRawPointer, _ url: String) -> Bool {
    accepted = Array(url.utf8).withUnsafeBufferPointer {
      exact_session_open(session, $0.baseAddress, $0.count)
    }
    return true
  }
  func take(_ session: UnsafeMutableRawPointer) -> UnsafeMutableRawPointer? {
    exact_session_take(session)
  }
}
"#);
    } else {
        swift.push_str(
            r#"struct AppProtocolOpens {
  @inline(__always) func finish(_ host: SessionView) {}
  @inline(__always) func take(_ session: UnsafeMutableRawPointer) -> UnsafeMutableRawPointer? {
    exact_session_take(session)
  }
}
@MainActor func openMacProtocol(_ app: ExactMacAppDelegate, _ route: String) {
  let views = NSApp.windows.compactMap { ($0 as? ExactWindow)?.sessionView }
  let live = views.filter { !$0.retired }
  guard let view = live.first(where: \.isPrimaryWindow) ?? live.first,
    let session = view.session else { return }
  let opened = Array(route.utf8).withUnsafeBufferPointer {
    exact_session_open(session, $0.baseAddress, $0.count)
  }
  if opened { view.take() }
}
"#,
        );
    }
    let account_windows = selected.account.as_ref().is_some_and(|a| a.windows);
    hooks! { swift, windows || account_windows;
        "closeAuxiliarySessions(_ app: ExactMacAppDelegate)" =>
            "(app.windowRegistryStorage as? MacWindowRegistry)?.teardownAuxiliarySessions()";
    }
    hooks! { swift, windows;
        "createMacExactApp(_ planData: Data) -> UnsafeMutableRawPointer?" =>
            "withDecodedPlanBytes(planData) { exact_app_create($0.baseAddress, $0.count) }", "nil";
        "destroyMacExactApp(_ app: UnsafeMutableRawPointer)" => "exact_app_destroy(app)";
        "findAppWindowByTarget(_ app: UnsafeMutableRawPointer?, _ targetId: String) -> UInt64" => [r#"{
  guard let app else { return 0 }
  return Array(targetId.utf8).withUnsafeBufferPointer {
    exact_app_find_window_by_target(app, $0.baseAddress, $0.count)
  }
}"#], "0";
    }
    if windows {
        swift_sources!(header; selected.window_name => ["void *exact_app_for_window(void *, const uint8_t *, size_t);\n"]);
        swift_sources! { swift;
            !selected.worker_engine => [r#"private final class MacWindowWakeBox {
  weak var view: SessionView?
  init(_ view: SessionView) { self.view = view }
}
"#];
            true => [r#"func createAppSessionInApp(
  _ host: SessionView, _ owner: UnsafeMutableRawPointer, _ id: UInt64,
  _ primary: Bool, _ rooted: Bool, _ w: Float, _ h: Float, _ font: Float, _ url: String
) -> UnsafeMutableRawPointer? {
"#];
            selected.archive_plan.switch_control => ["  _ = macSwitchSize\n"];
            selected.sized_field => ["  _ = macFieldSamples\n"];
            selected.sized_select => ["  _ = macSelectSamples\n"];
            selected.sized_button => ["  _ = macButtonSamples\n"];
            selected.field => ["  _ = macFieldBorder\n"];
            selected.window_name => [r#"  guard let delegate = NSApp.delegate as? ExactMacAppDelegate,
    let registry = delegate.windowRegistryStorage as? MacWindowRegistry else { return nil }
  let launch = primary ? nil : Array(registry.windowName(id).utf8).withUnsafeBufferPointer {
    exact_app_for_window(owner, $0.baseAddress, $0.count)
  }
  guard primary || launch != nil else { return nil }
  defer { if let launch { exact_app_destroy(launch) } }
  let app = launch ?? owner
"#] else "  let app = owner\n";
        }
        let intent = if selected.worker_engine {
            header.push_str("void *exact_worker_create_mac_window(void *, uint64_t, bool, bool, float, float, float, void *, ExactWorkerCtxCreate, ExactWorkerCtxDrop, ExactWorkerStyledMeasure);\n");
            header.push_str("uint32_t exact_worker_take_window_intent(void *, const uint8_t **, size_t *, const uint8_t **, size_t *, bool *, uint64_t *);\n");
            let fonts = if selected.worker_needs_faces() {
                "Unmanaged.passRetained(makeMacFontSeed()).toOpaque(), nil, dropMacFontSeed, measureMacFontSeed"
            } else {
                "nil, createWorkerCoreTextContext, dropWorkerCoreTextContext, measureWorkerCoreText"
            };
            swift.push_str(&format!("  return exact_worker_create_mac_window(app, id, primary, rooted, w, h, font, {fonts})\n}}\n"));
            "exact_worker_take_window_intent"
        } else {
            swift.push_str(
                r#"  let wakeBox = Unmanaged.passRetained(MacWindowWakeBox(host)).toOpaque()
  let wakeFn: @convention(c) (UnsafeMutableRawPointer?) -> Void = { ctx in
    guard let ctx else { return }
    let box = Unmanaged<MacWindowWakeBox>.fromOpaque(ctx).takeUnretainedValue()
    DispatchQueue.main.async { [weak box] in
      box?.view?.take()
    }
  }
  let wakeDrop: @convention(c) (UnsafeMutableRawPointer?) -> Void = { ctx in
    guard let ctx else { return }
    Unmanaged<MacWindowWakeBox>.fromOpaque(ctx).release()
  }
  return (macWindowOpensAtCreation ? Array(url.utf8) : []).withUnsafeBufferPointer { buf in
    exact_session_create_styled_in_app(
      app, id, primary, rooted, w, h, font, measureStyledTextMac, appLinks(macWindowOpensAtCreation),
      buf.baseAddress, buf.count, wakeBox, wakeFn, wakeDrop)
  }
}
"#,
            );
            "exact_session_take_window_intent"
        };
        swift.extend([
            "@MainActor func drainAppWindowIntents(_ host: SessionView) {\n",
            if selected.embedded_routes { "  guard checkEmbeddedRoutes(host, epoch: exact_app_auth_epoch(host.appHandle)) else { return }\n" } else { "" },
            r#"  guard let session = host.session, let app = NSApp.delegate as? ExactMacAppDelegate,
    let registry = app.windowRegistryStorage as? MacWindowRegistry,
    registry.checkOpening(host, epoch: exact_app_auth_epoch(host.appHandle))
  else { return }
  while true {
    var urlPtr, tgtPtr: UnsafePointer<UInt8>?
    var urlLen = 0, tgtLen = 0
    var flag = false
    var epoch: UInt64 = 0
    let kind = "#,
            intent,
            r#"(
      session, &urlPtr, &urlLen, &tgtPtr, &tgtLen, &flag, &epoch)
    if kind == 0 { break }
    guard epoch == exact_app_auth_epoch(host.appHandle) else { continue }
    if kind == 1 || kind == 3 || kind == 4 {
      let url = urlPtr.map { String(decoding: UnsafeBufferPointer(start: $0, count: urlLen), as: UTF8.self) } ?? "/"
      let target = tgtPtr.map { String(decoding: UnsafeBufferPointer(start: $0, count: tgtLen), as: UTF8.self) }
      registry.appHandle = app.appHandle
      registry.openWindow(
        askedBy: host, planData: app.planData, url: url, target: target ?? "", reuse: flag, epoch: epoch,
        placement: kind == 3 ? .tab : kind == 4 ? .separate : .automatic)
    } else if kind == 2 && !host.isPrimaryWindow {
"#,
            if selected.embedded_routes { "      if closeEmbeddedRoute(host) { return }\n" } else { "" },
            r#"      if flag { host.window?.close() } else { host.window?.performClose(nil) }
      return
    }
  }
}
"#,
        ]);
    } else {
        swift.push_str(
            r#"@inline(__always) func createAppSessionInApp(_ host: SessionView, _ app: UnsafeMutableRawPointer, _ id: UInt64, _ primary: Bool, _ rooted: Bool, _ w: Float, _ h: Float, _ font: Float, _ url: String) -> UnsafeMutableRawPointer? { nil }
"#,
        );
        // The windows of a signed-in app come with its account's own links.
        if !account_windows {
            swift
                .push_str("@inline(__always) func drainAppWindowIntents(_ host: SessionView) {}\n");
        }
    }

    swift_sources!(swift; selected.replace_text => [
        include_str!("../../../apple/selection/TextReplacement.swift"),
        include_str!("../swift/ReplaceText.swift"),
        if selected.field_selection {
            include_str!("../swift/SelectionReplacement.swift")
        } else {
            include_str!("../swift/PlainReplacement.swift")
        }
    ] else "struct MacTextReplacement {\n  init(_ host: SessionView, _ ids: @autoclosure () -> [UInt32]) {}\n  func owns(_ id: UInt32, _ generation: UInt32) -> Bool { false }\n  @inline(__always) mutating func consume(_ host: SessionView, _ kind: UInt32, _ arg: UInt32) -> Bool { false }\n}\n");
    swift_sources!(swift; selected.archive_plan.text_ranges => [
        include_str!("../../../apple/selection/EditorText.swift"),
        include_str!("../swift/RangeCommits.swift")
    ] else r#"@inline(__always) func macTextChanged<T>(_: T) {}
@inline(__always) func macTextName<T>(_: T) -> String { "" }
@MainActor @inline(__always) func addMacPressRange(_ host: SessionView, _ button: UInt32, to value: inout String) {}
struct MacRangeCommits {
  @inline(__always) mutating func consume(_ host: SessionView, _ kind: UInt32, _ arg: UInt32) -> Bool { false }
}
"#);
    hooks! { swift, selected.select_text;
        @MainActor "selectMacFieldText(_ host: SessionView, _ id: UInt32)" => [r#"{
  guard let field = appSearchField(host, id) ?? host.views[id], macFieldNodeId(field) == id,
    let owner = macInputWindow(host),
    (owner.firstResponder as? NSTextView)?.hasMarkedText() != true,
    host.focusMacNodeById(id, notifyEngine: true),
    let editor = owner.firstResponder as? NSTextView, host.activeFocusedMacNodeId() == id,
    !editor.hasMarkedText()
  else { return }
  editor.selectAll(nil)
}"#];
    }
    swift_sources!(swift; selected.prepare_editor => [r#"struct AppEditorIdle {
  static let enabled = true
  var pending: MacEditorWait?
  func activity() { pending?.postpone() }
}

@MainActor func prepareMacShortcutEditor(_ host: SessionView) {
  guard host.isWindowKey, host.firstFrameTime != nil, let window = host.window,
    window.fieldEditor(false, for: nil) == nil
  else { return }
  let wait = MacEditorWait()
  host.editorIdle.pending = wait
  wait.schedule(host, window)
}

final class MacEditorWait {
  private var deadline = DispatchTime.now() + .milliseconds(100)

  func postpone() { deadline = .now() + .milliseconds(100) }

  @MainActor func schedule(_ host: SessionView, _ window: NSWindow) {
    DispatchQueue.main.asyncAfter(deadline: deadline) { [weak self, weak host, weak window] in
      guard self != nil else { return }
      let idle = CFRunLoopObserverCreateWithHandler(
        nil, CFRunLoopActivity.beforeWaiting.rawValue, false, CFIndex.max
      ) { [weak self, weak host, weak window] _, _ in
        guard let self, let host, let window, !host.retired, host.isWindowKey,
          host.window === window
        else { return }
        // The run loop can wait between keys or scroll events. Move the
        // deadline on input, but keep only one wake pending for the window.
        if self.deadline > .now() {
          self.schedule(host, window)
          return
        }
        host.editorIdle.pending = nil
        guard window.firstResponder === host || window.firstResponder === window,
          window.fieldEditor(false, for: nil) == nil,
          let editor = window.fieldEditor(true, for: nil) as? NSTextView,
          editor.delegate == nil, editor.window == nil, editor.string.isEmpty
        else { return }
        // Initialize cursor services without attaching the editor or moving focus.
        editor.setSelectedRange(NSRange(location: 0, length: 0))
        host.prepareDialogGlass()
      }
      CFRunLoopAddObserver(CFRunLoopGetMain(), idle, .defaultMode)
    }
  }
}
"#] else r#"struct AppEditorIdle {
  static let enabled = false
  @inline(__always) func activity() {}
}
@inline(__always) func prepareMacShortcutEditor(_ host: SessionView) {}
"#);
    let archive = &selected.archive_plan;
    swift_sources!(swift; selected.opening_keys => [r#"struct AppOpeningKeys {
  private var events: [NSEvent]? = []
  var isOpening: Bool { events != nil }

  mutating func cancel() {
    events?.removeAll()
  }

  mutating func stop() {
    events = nil
  }

  @MainActor mutating func hold(_ event: NSEvent, _ host: SessionView) -> Bool {
    guard events != nil else { return false }
    switch event.type {
    case .keyDown, .keyUp:
      guard !host.retired, host.isWindowKey, event.window == nil || event.window === host.window
      else { return false }
      events?.append(event)
      resume(host)
      return true
    case .leftMouseDown, .rightMouseDown, .otherMouseDown:
      if host.firstFrameTime == nil { cancel() } else { stop() }
    default:
      break
    }
    return false
  }

"#,
        if archive.mac_store.is_some() && !archive.ibex_carrier {
            r#"  private var storeDeadline: DispatchTime?
  private var scheduled = false
  private var retrying = false

  @MainActor mutating func ready(_ host: SessionView) {
    // A local store can still be filling the first scene's placeholders.
    // Never hold typing for a native editor that already has focus.
    if host.window?.firstResponder is NSTextView { return deliver(host) }
    storeDeadline = .now() + .seconds(5)
    resume(host)
  }

  @MainActor mutating func resume(_ host: SessionView) {
    guard let deadline = storeDeadline, isOpening, !host.retired else { return }
    let idle = (host.callsStorage as? MacCalls).map { exact_mac_calls_idle($0.raw) } == true
    if DispatchTime.now() >= deadline || (idle && macEditsSettled(host, includingModules: false)) {
      storeDeadline = nil
      return deliver(host)
    }
    guard events?.isEmpty == false else { return }
    // Only a queued key needs a wake if local work never settles.
    if !scheduled {
      scheduled = true
      DispatchQueue.main.asyncAfter(deadline: deadline) { [weak host] in
        guard let host, host.openingKeys.storeDeadline != nil else { return }
        host.openingKeys.resume(host)
      }
    }
    // Store answers wake the window. An engine turn that changes no
    // views can finish silently after the last answer was delivered.
    guard idle, !retrying else { return }
    retrying = true
    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(8)) { [weak host] in
      guard let host else { return }
      host.openingKeys.retrying = false
      host.openingKeys.resume(host)
    }
  }
"#
        } else {
            r#"  @MainActor mutating func ready(_ host: SessionView) { deliver(host) }
  @inline(__always) func resume(_ host: SessionView) {}
"#
        },
        r#"
  @MainActor private mutating func deliver(_ host: SessionView) {
    guard events?.isEmpty == false, let window = host.window else {
      stop()
      return
    }
    // Let the first scene finish applying autofocus and unwind before delivering native events.
    DispatchQueue.main.async { [weak host, weak window] in
      guard let host, let keys = host.openingKeys.events else { return }
      host.openingKeys.stop()
      guard let window else { return }
      for key in keys {
        guard !host.retired, host.isWindowKey, host.window === window else { return }
        if replayMacEdit(host, window, key) { continue }
        window.sendEvent(key)
      }
    }
  }
}
"#] else r#"struct AppOpeningKeys {
  @inline(__always) func cancel() {}
  @inline(__always) func stop() {}
  @inline(__always) func ready(_ host: SessionView) {}
  @inline(__always) func resume(_ host: SessionView) {}
}
"#);
    let replay_keys = selected.opening_keys || selected.ordered_keys;
    if replay_keys {
        swift_sources!(swift; selected.field => [r#"// A replayed sendEvent bypasses AppKit's Edit menu. Keep the original event
// until focus settles, then validate the standard item against this window's editor.
@MainActor private func macStandardEdit(_ event: NSEvent) -> NSMenuItem? {
  guard event.type == .keyDown, event.modifierFlags.contains(.command),
    let key = event.charactersIgnoringModifiers,
    let menu = NSApp.mainMenu?.items.first(where: { $0.identifier?.rawValue == "Edit" })?.submenu
  else { return nil }
  let flags = event.modifierFlags.intersection([.command, .option, .control])
  let equivalent = event.modifierFlags.contains(.shift) ? key.uppercased() : key.lowercased()
  return menu.items.first {
    $0.target == nil && $0.action != nil && $0.keyEquivalent == equivalent
      && $0.keyEquivalentModifierMask == flags
  }
}

extension ExactWindow {
  override func performKeyEquivalent(with event: NSEvent) -> Bool {
    // A text area runs Undo itself, ahead of the keys before it.
    if let host = sessionView, holdMacEdit(host, self, event) { return true }
    if super.performKeyEquivalent(with: event) { return true }
    guard let host = sessionView, "#,
            optional(selected.opening_keys, "host.openingKeys.isOpening || "),
            r#"host.shortcutInput.hasPendingKey,
      !host.retired, host.isWindowKey,
      event.window == nil || event.window === self, macStandardEdit(event) != nil
    else { return false }
    return "#,
            optional(selected.opening_keys, "host.openingKeys.hold(event, host) || "),
            r#"host.shortcutInput.hold(event, host)
  }
}

@MainActor func replayMacEdit(_ host: SessionView, _ window: NSWindow, _ event: NSEvent) -> Bool {
  guard let item = macStandardEdit(event), let action = item.action else { return false }
  if host.shortcutInput.hold(event, host) { return true }
  guard macInputWindow(host) === window, let editor = window.firstResponder as? NSTextView,
    editor.window === window, !editor.hasMarkedText()
  else { return false }
  if editor.performKeyEquivalent(with: event) { return true }
  if editor.validateMenuItem(item) { _ = editor.tryToPerform(action, with: item) }
  return true
}
"#] else "@inline(__always) func replayMacEdit(_ host: SessionView, _ window: NSWindow, _ event: NSEvent) -> Bool { false }\n");
    }
    swift_sources!(swift; selected.ordered_keys && selected.field => [r#"@MainActor func holdMacEdit(_ host: SessionView, _ window: NSWindow, _ event: NSEvent) -> Bool {
  window.firstResponder is NSTextView && host.shortcutInput.hasPendingKey && !host.retired
    && AppShortcutInput.keyWindow(host) === window
    && (event.window == nil || event.window === window)
    && macStandardEdit(event) != nil && host.shortcutInput.hold(event, host)
}
"#] else "@inline(__always) func holdMacEdit(_ host: SessionView, _ window: NSWindow, _ event: NSEvent) -> Bool { false }\n");
    swift_sources!(header; selected.ordered_keys => [
        "bool exact_worker_key_needs_wake(void *, uint64_t);\n",
        "bool exact_worker_shortcut(void *, const ExactSceneTarget *, const ExactShownIdentity *, uint64_t);\n"
    ]);
    swift_sources!(swift; selected.ordered_keys => [include_str!("../swift/WorkerShortcut.swift")]
        else r#"struct AppShortcutInput {
  var hasPendingKey: Bool { false }
  @inline(__always) func queues(_ matches: (NSEvent) -> Bool) -> Bool { false }
  @inline(__always) func waitingForFocus(_ session: UnsafeMutableRawPointer) -> Bool { false }
  @inline(__always) func postFocus(_ session: UnsafeMutableRawPointer, _ target: ExactSceneTarget, _ snapshot: Snapshot, _ kind: UInt32, _ related: String) -> Bool {
    postAppNativeEvent(session, target, kind, related, snapshot)
  }
  @inline(__always) func cancel() {}
  @inline(__always) func hold(_ event: NSEvent, _ host: SessionView) -> Bool { false }
  @inline(__always) func holdPress(_ host: SessionView, _ node: UInt32, _ generation: UInt32) -> Bool { false }
  @inline(__always) func holdDefaultAction(_ host: SessionView, _ event: NSEvent, _ responder: NSResponder, _ target: ExactSceneTarget) -> Bool {
    queryAppNativeDecisionAllowed(host.session!, 0, target.node) == false
  }
  @MainActor @inline(__always) func postKey(_ host: SessionView, _ session: UnsafeMutableRawPointer, _ target: ExactSceneTarget, _ snapshot: Snapshot, _ event: NSEvent, composing: Bool = false) -> Bool {
    postAppNativeEvent(session, target, 6, macKeyboardPayload(host.macKeyFocus, target.node, event, composing: composing), snapshot)
  }
  @inline(__always) func post(_ host: SessionView, _ target: ExactSceneTarget, _ snapshot: Snapshot, _ activation: UInt64 = 0, _ value: String = "") -> Bool {
    postAppPress(host.session!, target, snapshot)
  }
}
"#);

    let gestures = selected.archive_plan.gestures;
    swift_sources!(header; gestures => [exact_apple_tool::build::GESTURE_BRIDGE_C_HEADER]);
    swift_sources!(swift; gestures => [
        include_str!("../../../apple/motion/GestureEvents.swift"),
        include_str!("../swift/GestureInput.swift")
    ]);
    if gestures {
        swift_sources!(swift; selected.swipe_cues => [
            "let changesSwipeCues = true\n",
            include_str!("../swift/SwipeCues.swift")
        ] else r#"let changesSwipeCues = false
@MainActor extension MacGestureInput {
  func playHaptic(_: UInt32, in _: SessionView, swipe _: Bool) {}
}
"#);
    }
    swift_sources!(swift; selected.reorder => [
        include_str!("../../../apple/motion/AppleReorder.swift"),
        &include_str!("../swift/Reorder.swift").replace("/* $final */", optional(!selected.swipes, "final")),
        optional(selected.lifts_selection, include_str!("../../../apple/motion/ReorderSelection.swift"))
    ]);
    swift.push_str(match (selected.reorder, selected.swipes) {
        (_, true) => "typealias AppPointerInput = MacSwipeInput\n",
        (true, false) => "typealias AppPointerInput = GestureSessionHost\n",
        (false, false) => "typealias AppPointerInput = MacPointerInput\n",
    });
    if selected.swipes {
        swift_sources!(swift; selected.long_presses => [include_str!("../swift/Hold.swift")]
            else r#"struct MacHoldClock {
  func time(_ sample: Double) -> Double { sample }
  func prepare(_ spec: inout String) {}
  func cancel() {}
  func update(_ input: MacSwipeInput) {}
}
"#);
    }
    swift_sources!(swift; selected.swipes => [
        optional(!selected.reorder, "typealias GestureSessionHost = MacGestureInput\n"),
        include_str!("../swift/SwipeInput.swift")
    ] else r#"extension SessionView {
  @inline(__always) func swiped(_ frame: CGRect, _ id: UInt32, _ snapshot: Snapshot) -> CGRect { frame }
}
"#);
    swift_sources!(swift; selected.hover => [
        include_str!("../swift/Hover.swift"),
        "@MainActor func macHoverControlNode(_ view: NSView) -> UInt32? {\n",
        optional(selected.video, "  if let video = view as? SceneVideoView { return video.nodeId }\n"),
        optional(selected.text_selection && selected.native_hints,
            "  if let text = view as? MacParagraph { return text.node }\n"),
        "  return macFieldNodeId(view) ?? macFormControlNodeId(view)\n}\n",
        optional(selected.hover_record, include_str!("../swift/HoverBox.swift")),
        if selected.run_hover {
            include_str!("../swift/InlineHover.swift")
        } else {
            r#"struct MacHoverRun {
  let element: UInt32
  func box(_: UInt32, _: Snapshot) -> NSRect? { nil }
}
@inline(__always) func macHoverRun(_: NSView, _: NSPoint) -> MacHoverRun? { nil }
"#
        }
    ]
        else r#"struct MacHoverPath {}
extension SessionView {
  @inline(__always) func updateHover(_ hit: NSView?, _ point: NSPoint = .zero) {}
  @inline(__always) func leaveHover(where leaves: (UInt32) -> Bool) {}
}
"#);
    swift_sources!(swift; selected.hover || selected.pointer => [include_str!("../swift/LeafPad.swift")]
        else "@inline(__always) func syncMacLeafPad(_ view: NSView, _ snapshot: Snapshot, _ id: UInt32, _ node: ExactSceneNode) {}\n");
    swift_sources!(swift; selected.archive_plan.layout_pan => [r#"
@MainActor func macPanChanged(_ view: NSView, _ snapshot: Snapshot, _ id: UInt32) -> Bool {
  let box = view as? SceneBoxView ?? (view as? SceneIdentifiedView)?.pad as? SceneBoxView
  let row: ExactSceneTransform? = snapshot.row(id, .transform)
  return ((box?.pointerTarget.touch ?? 0) ^ (row?.touch_action ?? 0)) & ~UInt32(59) != 0
}
"#] else "@inline(__always) func macPanChanged(_ view: NSView, _ snapshot: Snapshot, _ id: UInt32) -> Bool { false }\n");
    swift_sources!(swift; selected.pointer => [
        if selected.pointer_movement {
            "struct MacMovement { var previous: NSPoint? }\n"
        } else {
            "struct MacMovement { var previous: NSPoint? { get { nil } set {} } }\n"
        },
        &include_str!("../swift/Pointer.swift").replace("/* $final */", optional(!gestures, "final"))
    ]
        else r#"struct MacPointerTarget {
  var hits: Bool { false }
  var takesDrag: Bool { false }
}
struct MacPointerInput {
  @inline(__always) func trackSlider(_ host: SessionView, _ view: NSView, _ id: UInt32, _ event: NSEvent, _ track: (Bool) -> Void) -> Bool {
    track(false)
    return true
  }
  @inline(__always) func sliderMoved(_ host: SessionView, _ slider: NSView) -> Bool { true }
  @inline(__always) func route(_ host: SessionView, _ event: NSEvent, from sender: NSWindow? = nil) -> Bool { false }
  @inline(__always) func end(_ host: SessionView) {}
  @inline(__always) func revalidate(_ host: SessionView) {}
  @inline(__always) func cancel() {}
  @inline(__always) func leaveHover() {}
  @inline(__always) func moved(_ host: SessionView, _ event: NSEvent, _ hit: NSView?) {}
  @inline(__always) func cursor(_ hit: NSView?) -> NSCursor? { nil }
}
@inline(__always) func macHasPointerTarget(_ snapshot: Snapshot, _ id: UInt32) -> Bool { false }
@inline(__always) func applyMacPointerTarget(_ view: NSView, _ snapshot: Snapshot, _ id: UInt32) {}
"#);
    use exact_scene::state::{REGIONDRAG, REGIONNODRAG};
    swift_sources!(swift; selected.app_region => [
        &format!("private let macRegionDrag: UInt32 = {REGIONDRAG}, macRegionNoDrag: UInt32 = {REGIONNODRAG}\n"),
        include_str!("../swift/WindowRegion.swift")
    ]
        else r#"enum MacWindowRegion {
  case around
  var hits: Bool { false }
}
@inline(__always) func macWindowRegion(_ snapshot: Snapshot, _ id: UInt32) -> MacWindowRegion { .around }
@inline(__always) func applyMacWindowRegion(_ view: NSView, _ snapshot: Snapshot, _ id: UInt32) {}
@inline(__always) func macKeepsTextPress(_ snapshot: Snapshot, _ id: UInt32) -> Bool { false }
@inline(__always) func macMovesWindow(_ hit: NSView?, unless taker: NSView? = nil) -> Bool? { nil }
"#);
    swift.push_str("extension ExactWindow {\n  override func sendEvent(_ event: NSEvent) {\n");
    swift_sources!(swift; selected.pointer && selected.archive_plan.mac_first_click => [r#"    if event.type == .leftMouseDown, !isKeyWindow, event.belongs(to: self),
      let host = sessionView, host.activePointerRoot(in: self) != nil,
      let hit = host.contentHit(at: event.locationInWindow), macDeclinesFirstClick(hit)
    {
      super.sendEvent(event)
      return
    }
"#]);
    let keys = replay_keys || selected.editor_keys || selected.shortcuts;
    // A Control-click opens a context menu before a control takes it as a press.
    let menus = (selected.context_menus || selected.external_links) && selected.native_hints;
    swift_sources!(swift; keys || selected.pointer || selected.hover || menus => [
        "    if let host = sessionView, host.session != nil {\n",
        optional(selected.opening_keys, "      if host.openingKeys.hold(event, host) { return }\n"),
        optional(selected.shortcuts, "      if dispatchAppChord(host, event) { return }\n"),
        r#"      if host.shortcutInput.hold(event, host) { return }
      if host.routePointer(event, from: self) { return }
      if routeAppEditorKey(host, self, event) { return }
    }
"#
    ]);
    swift.push_str(
        r#"    if let host = sessionView, handleContentTab(event, host, from: host) { return }
    super.sendEvent(event)
  }
}
"#,
    );
    swift_sources!(swift; selected.editor_keys || selected.ordered_keys => [r#"@MainActor func macKeyRecipient(_ host: SessionView, _ input: NSWindow, _ event: NSEvent) -> NSWindow? {
  guard let sender = event.window, sender !== input else { return input }
  // AppKit can address a popover key to its parent while both windows share the editor.
  guard sender === host.window, let editor = input.firstResponder as? NSTextView,
    editor.window === input, sender.firstResponder === editor else { return nil }
  return sender
}
"#]);
    if selected.editor_keys {
        let expanded = exact_scene::state::EXPANDED;
        writeln!(
            swift,
            "private let macSendReturn: UInt32 = 5, macEditorExpanded: UInt32 = {expanded}"
        )
        .unwrap();
        hooks! { swift, selected.key_capture;
            @MainActor "macEditorHasKeyCapture(_ host: SessionView, _ snapshot: Snapshot, _ id: UInt32) -> Bool" => [r#"{
  var parent = UInt32(exactly: snapshot.parent(id))
  while let at = parent, let node = snapshot.node(at) {
    let captures = SceneFlag.keyCapture | SceneFlag.fieldKey
    if node.flags & (captures | SceneFlag.disabled) == captures {
      return appOpenDialogsCount(host) == 0 || isInsideOpenAppDialog(host, at, snapshot)
    }
    parent = UInt32(exactly: snapshot.parent(at))
  }
  return false
}"#], "false";
        }
    }
    hooks! { swift, selected.editor_keys;
        @MainActor "routeAppEditorKey(_ host: SessionView, _ window: NSWindow, _ event: NSEvent) -> Bool" => [r#"{
  guard event.type == .keyDown, host.editorData.delivered !== event,
    let input = macInputWindow(host), macKeyRecipient(host, input, event) === window,
    let editor = input.firstResponder as? NSTextView,
    let session = host.session, let snapshot = host.snapshot,
    let id = host.activeFocusedMacNodeId(), let node = snapshot.node(id),
    node.kind == SceneKind.field.rawValue, !snapshot.inert(id),
    node.flags & SceneFlag.disabled == 0
  else { return false }
  let target = ExactSceneTarget(revision: snapshot.header.revision, node: id, generation: node.generation)
  // AppKit keeps the press.
  if macHearsOnlyRelease(node.flags) { host.heldKeys.press(event, target, host) }
  guard node.flags & SceneFlag.fieldKey != 0 || macEditorHasKeyCapture(host, snapshot, id)
  else { return false }
  let composing = editor.hasMarkedText()
  // A worker cannot undo an edit or focus change that AppKit already made.
  let required = SceneFlag.fieldMultiline | SceneFlag.fieldKey
  let plain = event.modifierFlags.isDisjoint(with: [.command, .control, .option])
  let unmodified = plain && !event.modifierFlags.contains(.shift)
  let ownsKeys = !composing && unmodified && node.flags & required == required
  let arrow = event.keyCode == 125 || event.keyCode == 126
  let enter = event.keyCode == 36 || event.keyCode == 76
  let sends = ownsKeys && enter && snapshotFieldHints(snapshot, id)?.returnKey == macSendReturn
  let listKey = ownsKeys
    && (enter || arrow || event.keyCode == 48 || event.keyCode == 53)
    && ((snapshot.row(id, .authored) as ExactSceneAuthored?)?.state ?? 0) & macEditorExpanded != 0
  if appOpenDialogsCount(host) > 0 {
    guard isInsideOpenAppDialog(host, id, snapshot) else { return false }
    if !composing && !listKey && event.keyCode == 53 {
      requestCloseTopmostAppDialog(host)
      return true
    }
  }
  guard host.shortcutInput.postKey(host, session, target, snapshot, event, composing: composing)
  else { return false }
  host.heldKeys.press(event, target, host)
  host.editorData.delivered = event
  let navigation = (plain && event.keyCode == 48)
    || (unmodified && (arrow || [115, 119, 116, 121].contains(event.keyCode)))
  let held = navigation && !composing && !listKey
    && host.shortcutInput.holdDefaultAction(host, event, editor, target)
  host.take()
  // A search handler owns Escape. Native cancellation can revert the draft before
  // the worker returns its blur. The input method still owns marked text.
  return held || listKey || sends || (!composing && event.keyCode == 53) || window.firstResponder !== editor
    || host.activeFocusedMacNodeId() != id
}"#], "false";
    }

    if selected.worker_engine
        && (selected.host_commands || selected.dialogs || selected.ordered_keys)
    {
        header.push_str("void exact_worker_take_window_updates(void *, const ExactSceneAcknowledgement *, void *, void (*)(void *, uint32_t, uint32_t, uint32_t, uint64_t, uint32_t, uint32_t, uint32_t, const double *));\n");
        let replacements = selected.archive_plan.mac_replacements;
        swift_sources!(header; replacements => ["void *exact_worker_hold_revisions(void *);\nvoid exact_worker_finish_window_updates(void *);\n"]);
        swift_sources! { swift;
            replacements => [r#"func holdWorkerEdits(_ session: UnsafeMutableRawPointer, _ edits: MacTextReplacement) -> (() -> Void)? {
  guard edits.multiple, let batch = exact_worker_hold_revisions(session) else { return nil }
  return { exact_worker_finish_window_updates(batch) }
}
"#] else "@inline(__always) func holdWorkerEdits(_ session: UnsafeMutableRawPointer, _ edits: MacTextReplacement) -> (() -> Void)? { nil }\n";
            true => [include_str!("../swift/WorkerWindowUpdates.swift")];
            selected.archive_plan.restart_session => [include_str!("../swift/WorkerRestart.swift")];
            !selected.dialogs => ["@inline(__always) func applyWorkerDialog(_ host: SessionView, _ update: AppWindowUpdates.Update) {}\n"];
            true => ["@MainActor func applyWorkerHostCommand(_ host: SessionView, _ update: AppWindowUpdates.Update, _ reveal: inout MacReveal) {\n"];
            selected.ordered_keys => ["  if update.kind == 9 { return host.shortcutInput.finish(host, update.request, prevented: update.arg != 0) }\n"];
            selected.context_menus && selected.dialogs => [r#"  if update.kind == 4 {
    (host.menuHostStorage as? MacMenuHost)?.resolveMenu(update.request)
    return
  }
"#];
            selected.host_commands => ["  host.applyMacHostCommand(update.kind, update.arg, &reveal)\n"];
        }
        swift.push_str("}\n");
    } else {
        swift.push_str("struct AppWindowUpdates { @inline(__always) func drain(_ host: SessionView, _ session: UnsafeMutableRawPointer) -> Bool { true } }\n");
    }

    swift_sources! { swift;
        !selected.host_commands => ["@inline(__always) "];
        true => ["@MainActor func drainAppHostCommands(_ host: SessionView, _ session: UnsafeMutableRawPointer, _ shown: ExactSceneAcknowledgement? = nil) {\n"];
        selected.worker_engine && selected.host_commands => ["  if var ack = shown { _ = host.windowUpdates.drain(host, session, &ack) }\n"];
    }
    if selected.host_commands && !selected.worker_engine && !selected.origin && !selected.no_std {
        let prefix = selected.session_prefix();
        if selected.captured.is_some() {
            header.push_str(&format!(
                "uint32_t {prefix}take_host_commands(void *, void *, void (*)(void *, uint32_t, uint32_t));\n\
                 uint32_t {prefix}acknowledge_host_commands(void *, const ExactSceneAcknowledgement *, void *, void (*)(void *, uint32_t, uint32_t));\n"
            ));
        }
        swift.push_str(&format!(
            r#"  var commands: [(UInt32, UInt32)] = []
  let receive: @convention(c) (UnsafeMutableRawPointer?, UInt32, UInt32) -> Void = {{ ctx, kind, arg in
    ctx!.assumingMemoryBound(to: [(UInt32, UInt32)].self).pointee.append((kind, arg))
  }}
  withUnsafeMutablePointer(to: &commands) {{ buffer in
    if var ack = shown {{
      _ = {prefix}acknowledge_host_commands(session, &ack, buffer, receive)
    }} else {{
      _ = {prefix}take_host_commands(session, buffer, receive)
    }}
  }}
  if !commands.isEmpty {{ host.applyMacHostCommands(commands) }}
"#
        ));
    }
    swift.push_str("}\n");
}
