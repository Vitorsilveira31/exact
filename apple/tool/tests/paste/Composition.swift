// The scene double publishes one enabled field with a paste handler.
struct ExactSceneNode {
  let node: UInt32 = 1
  let generation: UInt32 = 1
  let flags: UInt32 = 0
}
struct ExactSceneFieldHints { let editor_events: UInt32 = 4 }
enum SceneFlag { static let disabled: UInt32 = 1 }
enum SceneTable { case fieldhints }
enum SceneNativeEvent { case paste }
struct Snapshot {
  func node(_ id: UInt32) -> ExactSceneNode? { ExactSceneNode() }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? { ExactSceneFieldHints() as? T }
  func fieldInert(_ id: UInt32) -> Bool { false }
  func nativeTarget(_ id: UInt32) -> UInt32? { id }
}
@MainActor final class SessionView {
  let snapshot: Snapshot? = Snapshot()
  var pastes: [String] = []
  var registered: Set<String> = []
  var refuses = false
  var refused = 0
  func textInputPermitsEdit(_ input: TextInputView) -> Bool { true }
  func nativeInput(
    _ target: UInt32, _ event: SceneNativeEvent, request: UInt64, value: String
  ) -> Bool {
    let fields = value.components(separatedBy: "\0")
    let files = stride(from: 0, to: fields.count, by: 4).map { fields[$0] }.prefix { !$0.isEmpty }
    XCTAssertEqual(Set(files), registered, "The event came before its files")
    if refuses {
      refused += 1
      return false
    }
    registered = []
    pastes.append(value)
    return true
  }
}
@MainActor func registerPickedFiles(
  _ host: SessionView, _ directory: URL, _ paths: [(String, String)]
) {
  host.registered = Set(paths.map { $0.0 })
}
@MainActor func forgetPickedFiles(_ host: SessionView, _ directory: URL) { host.registered = [] }

@MainActor protocol TextInputView: UIView, UITextInput { var textInputHost: SessionView? { get } }
class PasteAreaBase: UITextView, TextInputView { var textInputHost: SessionView? }
class PasteFieldBase: UITextField, TextInputView { var textInputHost: SessionView? }

extension PasteTests {
  func testComposition() throws {
    let host = SessionView()
    let area = PasteArea()
    let field = PasteField()
    (area.textInputHost, field.textInputHost) = (host, host)
    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 300, height: 300))
    window.makeKeyAndVisible()
    let paste = #selector(UIResponderStandardEditActions.paste(_:))
    let picture = UIGraphicsImageRenderer(size: CGSize(width: 1, height: 1)).image { _ in }
    let png = try XCTUnwrap(picture.pngData())
    for input: TextInputView in [area, field] {
      window.addSubview(input)
      XCTAssertTrue(input.becomeFirstResponder())
      host.pastes = []
      input.setMarkedText("か", selectedRange: NSRange(location: 1, length: 0))
      XCTAssertNotNil(input.markedTextRange)
      UIPasteboard.general.setData(png, forPasteboardType: "public.png")
      XCTAssertFalse(input.canPerformAction(paste, withSender: nil))
      input.paste(nil)
      XCTAssertNotNil(input.markedTextRange, "A picture ended the composition")
      UIPasteboard.general.string = "typed"
      input.paste(nil)
      RunLoop.current.run(until: Date().addingTimeInterval(1))
      XCTAssertEqual(host.pastes, [], "A paste arrived during composition")

      input.unmarkText()
      input.paste(nil)
      XCTAssertEqual(host.pastes, ["\0typed"])
      UIPasteboard.general.setData(png, forPasteboardType: "public.png")
      XCTAssertTrue(input.canPerformAction(paste, withSender: nil))
      input.paste(nil)
      let deadline = Date().addingTimeInterval(20)
      while host.pastes.count < 2 && Date() < deadline {
        RunLoop.current.run(until: Date().addingTimeInterval(0.1))
      }
      XCTAssertEqual(host.pastes.count, 2)
      XCTAssertTrue(host.pastes.last?.contains("/0/image.png\0image.png\0image/png\0") == true)
    }
    try checkCopies(area, host)
  }
}
