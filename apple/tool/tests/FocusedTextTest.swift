@MainActor class ExactModule {
  func destroy() {}
}
struct CallContext {}
struct LocalDesktopAccessibility_FocusedTextContextStreamInput { let functionKey: Int64 }
struct FocusedTextContext: Sendable {
  let presses: Int64
  let reason, app, control, role: String
  let editable: Bool
  let selectionLength: Int64
  let prefix: String
}

// Only one press runs at a time. The test waits for its reply before changing the editor.
private final class Editor: @unchecked Sendable {
  @MainActor init() {}
  let processIdentifier = getpid()
  let bundleIdentifier: String? = "example.editor"
  let isActive = true
  let pointer = AXUIElementCreateApplication(90000)
  var focus = AXUIElementCreateApplication(getpid())
  var trusted = true
  var secure = false
  var enabled = true
  var role = "AXTextField"
  var subrole = AXError.noValue
  var selection = CFRange(location: 33, length: 2)
  var text = Array(("😀" + String(repeating: "a", count: 31) + "🍵").utf16)
  @MainActor var handlers = [EventHandlerRef: EventHandlerUPP]()
  @MainActor var key: EventHotKeyID?
  @MainActor var busy = false
  @MainActor var removed: (() -> Void)?
  var reads = 0
  var afterRead: @Sendable () -> Void = {}
}

private let fixture = TaskLocal<Editor?>(wrappedValue: nil)
private var editor: Editor { fixture.get()! }
private struct NSWorkspace {
  static let shared = Self()
  var frontmostApplication: Editor? { editor }
}
private func AXIsProcessTrusted() -> Bool { editor.trusted }
private func IsSecureEventInputEnabled() -> Bool { editor.secure }

private func AXUIElementCopyAttributeValue(
  _ field: AXUIElement, _ name: CFString, _ result: inout CFTypeRef?
) -> AXError {
  switch name as String {
  case "AXFrontmost", "AXFocused": result = kCFBooleanTrue
  case "AXFocusedUIElement": result = editor.focus
  case "AXEnabled": result = NSNumber(value: editor.enabled)
  case "AXRole": result = editor.role as CFString
  case "AXSubrole":
    if editor.subrole != .success { return editor.subrole }
    result = "AXSecureTextField" as CFString
  case "AXSelectedTextRange": result = AXValueCreate(.cfRange, &editor.selection)
  case "AXNumberOfCharacters": result = NSNumber(value: editor.text.count)
  default: fatalError("unexpected read of \(name)")
  }
  return .success
}

private func AXUIElementGetPid(_ field: AXUIElement, _ owner: inout pid_t) -> AXError {
  owner = getpid()
  return .success
}

private func AXUIElementIsAttributeSettable(
  _ field: AXUIElement, _ name: CFString, _ value: inout DarwinBoolean
) -> AXError {
  precondition(name as String == "AXSelectedText")
  value = true
  return .success
}

private func AXUIElementCopyParameterizedAttributeValue(
  _ field: AXUIElement, _ name: CFString, _ parameter: AXValue, _ result: inout CFTypeRef?
) -> AXError {
  precondition(field == editor.focus && field != editor.pointer)
  precondition(name as String == "AXStringForRange")
  var range = CFRange()
  precondition(AXValueGetValue(parameter, .cfRange, &range))
  precondition(range.length == 32 && range.location == 1)
  result = editor.text.withUnsafeBufferPointer {
    CFStringCreateWithCharacters(nil, $0.baseAddress! + range.location, range.length)
  }
  editor.reads += 1
  editor.afterRead()
  return .success
}

@MainActor private func InstallEventHandler(
  _ target: EventTargetRef?, _ callback: @escaping EventHandlerUPP, _ count: Int,
  _ events: inout [EventTypeSpec], _ data: UnsafeMutableRawPointer, _ ref: inout EventHandlerRef?
) -> OSStatus {
  precondition(
    count == 2 && events.map { Int($0.eventKind) } == [kEventHotKeyPressed, kEventHotKeyReleased])
  ref = OpaquePointer(data)
  editor.handlers[ref!] = callback
  return noErr
}

@MainActor private func RemoveEventHandler(_ ref: EventHandlerRef) {
  precondition(editor.handlers.removeValue(forKey: ref) != nil)
  editor.removed?()
}

@MainActor private func RegisterEventHotKey(
  _ code: UInt32, _ modifiers: UInt32, _ id: EventHotKeyID, _ target: EventTargetRef?,
  _ options: Int, _ ref: inout EventHotKeyRef?
) -> OSStatus {
  precondition(code == kVK_F8 && modifiers == controlKey | shiftKey)
  guard !editor.busy, editor.key == nil else { return OSStatus(eventHotKeyExistsErr) }
  editor.key = id
  ref = OpaquePointer(bitPattern: 1)
  return noErr
}

@MainActor private func UnregisterEventHotKey(_ ref: EventHotKeyRef) {
  precondition(editor.key != nil)
  editor.key = nil
}

@MainActor private func send(_ kind: Int, wrongKey: Bool = false) {
  precondition(editor.handlers.count == 1)
  let (ref, callback) = editor.handlers.first!
  var id = editor.key!
  if wrongKey { id.id &+= 1 }
  var event: EventRef?
  precondition(CreateEvent(nil, OSType(kEventClassKeyboard), UInt32(kind), 0, 0, &event) == noErr)
  defer { ReleaseEvent(event) }
  precondition(
    SetEventParameter(
      event, EventParamName(kEventParamDirectObject), EventParamType(typeEventHotKeyID),
      MemoryLayout.size(ofValue: id), &id) == noErr)
  let status = callback(nil, event, UnsafeMutableRawPointer(ref))
  precondition(status == (wrongKey ? OSStatus(eventNotHandledErr) : noErr))
}

@main struct Main {
  @MainActor static func main() async {
    alarm(10)
    await fixture.withValue(Editor()) {
      let module = DesktopAccessibilityModule()
      @MainActor func open(_ number: Int64) -> AsyncStream<FocusedTextContext>.Iterator {
        module.focusedTextContext(context: CallContext(), args: .init(functionKey: number))
          .makeAsyncIterator()
      }
      @MainActor func rejected(_ number: Int64) async {
        var attempt = open(number)
        let refusal = await attempt.next(isolation: #isolation)
        let end = await attempt.next(isolation: #isolation)
        precondition(refusal?.reason.contains("Choose") == true && end == nil)
      }
      await rejected(13)
      editor.busy = true
      await rejected(8)
      precondition(editor.handlers.isEmpty && editor.key == nil)
      editor.busy = false
      // Resubscribe before the main actor runs the first stream's termination task.
      _ = open(8)
      var events = open(8)
      let firstMessage = await events.next(isolation: #isolation)
      precondition(firstMessage?.reason.contains("Control-Shift-F8") == true)
      await rejected(8)
      send(kEventHotKeyPressed, wrongKey: true)
      precondition(editor.reads == 0)
      @MainActor func press() async -> FocusedTextContext {
        send(kEventHotKeyPressed)
        send(kEventHotKeyPressed)
        send(kEventHotKeyReleased)
        return await events.next(isolation: #isolation)!
      }
      let first = await press()
      precondition(first.presses == 1 && first.app == "example.editor" && first.editable)
      precondition(first.role == "AXTextField" && !first.control.isEmpty)
      precondition(first.prefix == String(repeating: "a", count: 31) && first.selectionLength == 2)
      editor.selection = CFRange(location: 0, length: 0)
      editor.enabled = false
      let start = await press()
      precondition(start.presses == 2 && start.prefix.isEmpty && start.control == first.control)
      precondition(!start.editable)
      editor.enabled = true
      @MainActor func refused() async {
        let result = await press()
        precondition(result.app.isEmpty && result.control.isEmpty && result.prefix.isEmpty)
        precondition(!result.reason.isEmpty && !result.editable && result.selectionLength == 0)
      }
      editor.selection = CFRange(location: 33, length: Int.max)
      await refused()
      editor.selection.length = 2
      editor.trusted = false
      await refused()
      editor.trusted = true
      editor.secure = true
      await refused()
      editor.secure = false
      editor.role = "AXSecureTextField"
      await refused()
      editor.role = "AXTextArea"
      editor.subrole = .success
      await refused()
      editor.subrole = .cannotComplete
      await refused()
      precondition(editor.reads == 1)
      editor.subrole = .attributeUnsupported
      let area = await press()
      precondition(area.role == "AXTextArea" && area.prefix == first.prefix, "absent subrole")
      editor.subrole = .noValue
      editor.text = Array(("ab" + String(repeating: "c", count: 30) + "😀d").utf16)
      let split = await press()
      precondition(split.prefix == "b" + String(repeating: "c", count: 30), "split at caret")
      let original = editor.text[15]
      editor.text[15] = 0xD800
      await refused()
      editor.text[15] = 0xDC00
      await refused()
      editor.text[15] = original
      editor.afterRead = { editor.trusted = false }
      await refused()
      editor.trusted = true
      editor.afterRead = { editor.selection.length = 0 }
      await refused()
      editor.afterRead = { editor.focus = editor.pointer }
      await refused()
      precondition(editor.reads == 8)
      editor.focus = AXUIElementCreateApplication(getpid())
      let progress = AsyncStream<String>.makeStream()
      var steps = progress.stream.makeAsyncIterator()
      let resume = DispatchSemaphore(value: 0)
      editor.afterRead = {
        progress.continuation.yield("reading")
        resume.wait()
        precondition(Task.isCancelled)
        progress.continuation.yield("cancelled")
      }
      editor.removed = { progress.continuation.yield("removed") }
      send(kEventHotKeyPressed)
      let reading = await steps.next()
      precondition(reading == "reading")
      let consumer = Task { @MainActor in await events.next(isolation: #isolation) }
      consumer.cancel()
      let end = await consumer.value
      precondition(end == nil)
      let removed = await steps.next()
      precondition(removed == "removed" && editor.key == nil && editor.handlers.isEmpty)
      resume.signal()
      let cancelled = await steps.next()
      precondition(cancelled == "cancelled")

      var replacement = open(8)
      let ready = await replacement.next(isolation: #isolation)
      precondition(ready?.reason == firstMessage?.reason && editor.key != nil)
      module.destroy()
      let closed = await replacement.next(isolation: #isolation)
      precondition(closed == nil && editor.key == nil && editor.handlers.isEmpty)
    }
  }
}
