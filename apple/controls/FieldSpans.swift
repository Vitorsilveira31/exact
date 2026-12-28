#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

func fieldSpans(_ wire: String) -> [ExactSceneFieldSpan]? {
  let width = MemoryLayout<ExactSceneFieldSpan>.stride
  guard let data = Data(base64Encoded: wire), data.count.isMultiple(of: width) else { return nil }
  return data.withUnsafeBytes { bytes in
    stride(from: 0, to: bytes.count, by: width).map {
      bytes.loadUnaligned(fromByteOffset: $0, as: ExactSceneFieldSpan.self)
    }
  }
}

extension ExactSceneFieldSpan {
  var range: NSRange { NSRange(location: Int(start), length: Int(end) - Int(start)) }

  @MainActor func paint(
    _ colour: (UInt32, UInt32) -> Any, _ add: (NSAttributedString.Key, Any) -> Void
  ) {
    if flags & 1 != 0 { add(.foregroundColor, colour(light, dark)) }
    if flags & 2 != 0 { add(.backgroundColor, colour(background_light, background_dark)) }
    if flags & 8 != 0 { add(.underlineStyle, NSUnderlineStyle.single.rawValue) }
    if flags & 16 != 0 { add(.strikethroughStyle, NSUnderlineStyle.single.rawValue) }
  }
}

extension NSTextLayoutManager {
  @MainActor func paintField(
    _ spans: [ExactSceneFieldSpan], _ length: Int, _ fragment: NSTextRange?,
    _ colour: (UInt32, UInt32) -> Any
  ) {
    guard let content = textContentManager else { return }
    let origin = content.documentRange.location
    for span in spans {
      let end = min(Int(span.end), length)
      guard Int(span.start) < end,
        let a = content.location(origin, offsetBy: Int(span.start)),
        let b = content.location(origin, offsetBy: end),
        var range = NSTextRange(location: a, end: b)
      else { continue }
      if let fragment {
        guard let part = range.intersection(fragment) else { continue }
        range = part
      }
      span.paint(colour) { key, value in
        addRenderingAttribute(key, value: value, for: range)
      }
    }
  }
}

/// Confirming the same candidate can skip both edit and selection callbacks.
@MainActor enum FieldPaintCompletion {
  private static let key = unsafeBitCast(FieldPaintCompletion.self, to: UnsafeRawPointer.self)

  static func observer(_ editor: AnyObject) -> CFRunLoopObserver? {
    objc_getAssociatedObject(editor, key).map { $0 as! CFRunLoopObserver }
  }

  static func cancel(_ editor: AnyObject) {
    if let previous = observer(editor) {
      CFRunLoopObserverInvalidate(previous)
      objc_setAssociatedObject(editor, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
  }

  static func watch<Editor: AnyObject>(
    _ editor: Editor, marked: @escaping (Editor) -> Bool, repaint: @escaping (Editor) -> Void
  ) {
    guard objc_getAssociatedObject(editor, key) == nil else { return }
    let observer = CFRunLoopObserverCreateWithHandler(
      nil, CFRunLoopActivity.beforeWaiting.rawValue, true, 0
    ) { [weak editor] observer, _ in
      guard let editor else { return CFRunLoopObserverInvalidate(observer) }
      guard !marked(editor) else { return }
      cancel(editor)
      repaint(editor)
    }
    objc_setAssociatedObject(editor, key, observer, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    CFRunLoopAddObserver(CFRunLoopGetMain(), observer, .commonModes)
  }
}
