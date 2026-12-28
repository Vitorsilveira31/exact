#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

/// A pill of a field that hears a press, before its place on the screen is known.
struct FieldPress {
  let press: AtomPress, source: String, name: String
  var range: NSRange { NSRange(press.start..<press.end) }
}

extension FieldAtoms {
  /// The field's pills that hear a press.
  func presses(_ id: UInt32, _ storage: NSTextStorage, plain: Bool) -> [FieldPress] {
    places(storage, plain: plain).compactMap { range, row, name in
      guard var press = pillPress(row, id) else { return nil }
      (press.start, press.end) = (range.location, NSMaxRange(range))
      let source = (storage.string as NSString).substring(with: range)
      return FieldPress(press: press, source: source, name: name)
    }
  }
}
