import AppKit
import Carbon
import ExactAppModules
import ExactModules
import os

final class DesktopAccessibilityModule: ExactModule {
  private var keys = [Int64: Shortcut]()

  func focusedTextContext(
    context: CallContext, args: LocalDesktopAccessibility_FocusedTextContextStreamInput
  ) -> AsyncStream<FocusedTextContext> {
    AsyncStream(bufferingPolicy: .bufferingNewest(1)) { output in
      let number = args.functionKey
      // A replacement stream can open before the termination task runs on the main actor.
      if let old = keys[number], old.retired.withLock({ $0 }) {
        old.stop()
        keys[number] = nil
      }
      let key = Shortcut(output)
      guard keys[number] == nil, key.register(number) else {
        output.yield(.empty(0, "Choose another function key from F1 to F12."))
        key.stop()
        return
      }
      keys[number] = key
      output.onTermination = { [weak self, weak key, retired = key.retired] _ in
        retired.withLock { $0 = true }
        Task { @MainActor in
          guard let key, self?.keys[number] === key else { return }
          key.stop()
          self?.keys[number] = nil
        }
      }
      output.yield(.empty(0, "Press Control-Shift-F\(number) in the editor."))
    }
  }

  override func destroy() {
    for key in keys.values { key.stop() }
    keys.removeAll()
  }
}

extension FocusedTextContext {
  fileprivate static func empty(_ presses: Int64, _ reason: String) -> Self {
    Self(
      presses: presses, reason: reason, app: "", control: "", role: "", editable: false,
      selectionLength: 0, prefix: "")
  }
}

@MainActor
private final class Shortcut {
  let hotKey = EventHotKeyID(
    signature: .random(in: 1...UInt32.max), id: .random(in: 1...UInt32.max))
  let output: AsyncStream<FocusedTextContext>.Continuation
  let reader = CaretReader()
  let retired = OSAllocatedUnfairLock(initialState: false)
  var handler: EventHandlerRef?
  var key: EventHotKeyRef?
  var down = false
  var presses: Int64 = 0
  var pending: Task<Void, Never>?

  init(_ output: AsyncStream<FocusedTextContext>.Continuation) {
    self.output = output
  }

  func register(_ number: Int64) -> Bool {
    let codes = [
      kVK_F1, kVK_F2, kVK_F3, kVK_F4, kVK_F5, kVK_F6,
      kVK_F7, kVK_F8, kVK_F9, kVK_F10, kVK_F11, kVK_F12,
    ]
    guard (1...12).contains(number) else { return false }
    var events = [kEventHotKeyPressed, kEventHotKeyReleased].map {
      EventTypeSpec(eventClass: OSType(kEventClassKeyboard), eventKind: UInt32($0))
    }
    let target = GetApplicationEventTarget()
    let callback: EventHandlerUPP = { _, event, data in
      var hot = EventHotKeyID()
      guard let data, let event,
        GetEventParameter(
          event, EventParamName(kEventParamDirectObject), EventParamType(typeEventHotKeyID),
          nil, MemoryLayout.size(ofValue: hot), nil, &hot) == noErr
      else { return OSStatus(eventNotHandledErr) }
      let key = Unmanaged<Shortcut>.fromOpaque(data).takeUnretainedValue()
      return MainActor.assumeIsolated {
        guard hot.signature == key.hotKey.signature, hot.id == key.hotKey.id else {
          return OSStatus(eventNotHandledErr)
        }
        key.edge(GetEventKind(event) == kEventHotKeyPressed)
        return noErr
      }
    }
    guard
      InstallEventHandler(
        target, callback, 2, &events, Unmanaged.passUnretained(self).toOpaque(), &handler
      ) == noErr
    else { return false }
    return RegisterEventHotKey(
      UInt32(codes[Int(number) - 1]), UInt32(controlKey | shiftKey),
      hotKey, target, 0, &key) == noErr
  }

  func stop() {
    pending?.cancel()
    if let key { UnregisterEventHotKey(key) }
    if let handler { RemoveEventHandler(handler) }
    key = nil
    handler = nil
    output.finish()
  }

  func edge(_ pressed: Bool) {
    guard pressed != down, !retired.withLock({ $0 }) else { return }
    down = pressed
    guard pressed else { return }
    presses += 1
    pending?.cancel()
    let denied = FocusedTextContext.empty(
      presses, "Check Accessibility permission and focus a regular text field.")
    guard permitted else {
      output.yield(denied)
      return
    }
    guard let app = NSWorkspace.shared.frontmostApplication, let bundle = app.bundleIdentifier
    else {
      output.yield(.empty(presses, "Focus an editor and try again."))
      return
    }
    pending = Task { [reader, presses, output] in
      let result = await reader.read(app.processIdentifier, bundle, presses)
      guard !Task.isCancelled else { return }
      output.yield(permitted && app.isActive ? result : denied)
    }
  }
}

private var permitted: Bool {
  !Task.isCancelled && AXIsProcessTrusted() && !IsSecureEventInputEnabled()
}

// AX messages can wait on the editor. Keep them off the main thread.
private actor CaretReader {
  private var previous: AXUIElement?
  private var control = ""

  func read(_ pid: pid_t, _ bundle: String, _ presses: Int64) -> FocusedTextContext {
    let failure = FocusedTextContext.empty(presses, "Focus a regular text field and try again.")
    guard let start = focus(pid) else { return failure }
    let end = start.selection.location
    let length = min(32, end)
    var range = CFRange(location: end - length, length: length)
    var prefix = ""
    if length > 0 {
      var value: CFTypeRef?
      guard let parameter = AXValueCreate(.cfRange, &range), permitted,
        AXUIElementCopyParameterizedAttributeValue(
          start.field, kAXStringForRangeParameterizedAttribute as CFString, parameter, &value
        ) == .success, let value, CFGetTypeID(value) == CFStringGetTypeID()
      else { return failure }
      let text = value as! CFString
      guard CFStringGetLength(text) == length else { return failure }
      var units = [UniChar](repeating: 0, count: length)
      CFStringGetCharacters(text, CFRange(location: 0, length: length), &units)
      let skip = range.location > 0 && CFStringIsSurrogateLowCharacter(units[0]) ? 1 : 0
      let trim = CFStringIsSurrogateHighCharacter(units[length - 1]) ? 1 : 0
      let window = units.dropFirst(skip).dropLast(trim)
      prefix = String(decoding: window, as: UTF16.self)
      guard prefix.utf16.elementsEqual(window) else { return failure }
    }
    guard let current = focus(pid), CFEqual(start.field, current.field),
      current.role == start.role, current.editable == start.editable,
      current.selection.location == start.selection.location,
      current.selection.length == start.selection.length, permitted
    else { return failure }
    if previous.map({ CFEqual($0, start.field) }) != true {
      previous = start.field
      control = UUID().uuidString
    }
    return FocusedTextContext(
      presses: presses, reason: "", app: bundle, control: control, role: start.role,
      editable: start.editable, selectionLength: Int64(start.selection.length), prefix: prefix)
  }

  private func focus(_ pid: pid_t) -> (
    field: AXUIElement, role: String, editable: Bool, selection: CFRange
  )? {
    guard permitted else { return nil }
    let app = AXUIElementCreateApplication(pid)
    func attribute(_ element: AXUIElement, _ name: String) -> CFTypeRef? {
      var value: CFTypeRef?
      guard AXUIElementCopyAttributeValue(element, name as CFString, &value) == .success else {
        return nil
      }
      return value
    }
    guard attribute(app, kAXFrontmostAttribute) as? Bool == true,
      let raw = attribute(app, kAXFocusedUIElementAttribute),
      CFGetTypeID(raw) == AXUIElementGetTypeID()
    else { return nil }
    let field = raw as! AXUIElement
    var owner: pid_t = 0
    var subrole: CFTypeRef?
    var settable = DarwinBoolean(false)
    var selection = CFRange()
    guard AXUIElementGetPid(field, &owner) == .success, owner == pid,
      attribute(field, kAXFocusedAttribute) as? Bool == true,
      let enabled = attribute(field, kAXEnabledAttribute) as? Bool,
      let role = attribute(field, kAXRoleAttribute) as? String,
      role == kAXTextAreaRole || role == kAXTextFieldRole
    else { return nil }
    switch AXUIElementCopyAttributeValue(field, kAXSubroleAttribute as CFString, &subrole) {
    case .noValue, .attributeUnsupported: break
    case .success where subrole as? String == kAXSearchFieldSubrole: break
    default: return nil
    }
    guard
      AXUIElementIsAttributeSettable(field, kAXSelectedTextAttribute as CFString, &settable)
        == .success,
      let value = attribute(field, kAXSelectedTextRangeAttribute),
      CFGetTypeID(value) == AXValueGetTypeID(),
      AXValueGetValue(value as! AXValue, .cfRange, &selection),
      let count = attribute(field, kAXNumberOfCharactersAttribute) as? Int,
      selection.location >= 0, selection.location <= count,
      selection.length >= 0, selection.length <= count - selection.location
    else { return nil }
    return (field, role, enabled && settable.boolValue, selection)
  }
}
