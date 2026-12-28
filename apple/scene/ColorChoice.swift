import CoreGraphics

/// The colour that an `input type="color"` shows while the person and the app both set it.
struct ColorChoice {
  let alpha: Bool

  init(alpha: Bool = false) { self.alpha = alpha }

  static func supportsAlpha(_ row: ExactSceneFormControl?) -> Bool { row?.colorAlpha ?? false }

  private(set) var current = ""
  /// The last value of the scene. The person's colour stays until the app writes another one.
  private var shown: String?
  /// Colours sent to the app that the scene has not shown yet.
  private var sent: [String] = []
  /// The colour that the open picker started from.
  private var start: String?
  private var picked = false

  /// The colour to display for the scene's value, or nil to keep the one on display.
  mutating func take(_ text: String) -> CGColor? {
    guard text != shown else { return nil }
    shown = text
    // The answer to an earlier colour must not take back a later one.
    if let answered = sent.firstIndex(of: text) {
      sent.removeFirst(answered + 1)
      return nil
    }
    return settle(text)
  }

  /// The colour to display once the app has answered, or nil if it is on display.
  mutating func settle(_ text: String) -> CGColor? {
    sent = []
    shown = text
    let color = Self.color(text, alpha: alpha)
    guard let value = Self.text(color, alpha: alpha), value != current else { return nil }
    current = value
    return color
  }

  mutating func open() { (start, picked) = (current, false) }

  /// The value to send with `input`, or nil if it is the one on display.
  mutating func pick(_ color: CGColor) -> String? {
    guard let text = Self.text(color, alpha: alpha), text != current else { return nil }
    current = text
    picked = true
    sent.append(text)
    return text
  }

  /// The value to send with `change`: a person has chosen another colour than the first.
  mutating func close() -> String? {
    defer { (start, picked) = (nil, false) }
    return picked && start != current ? current : nil
  }

  /// A missing alpha byte means opaque. Invalid values fall back to opaque black.
  static func color(_ text: String, alpha: Bool = false) -> CGColor {
    let digits = text.dropFirst()
    let rgba = alpha && digits.count == 8
    let valid = text.first == "#" && (rgba || digits.count == 6) && digits.allSatisfy(\.isHexDigit)
    let value = valid ? UInt32(digits, radix: 16) : nil
    let bits = rgba ? value ?? 255 : (value ?? 0) << 8 | 255
    let part = { (shift: UInt32) in CGFloat(bits >> shift & 0xff) / 255 }
    return CGColor(srgbRed: part(24), green: part(16), blue: part(8), alpha: part(0))
  }

  static func text(_ color: CGColor, alpha: Bool = false) -> String? {
    guard let space = CGColorSpace(name: CGColorSpace.sRGB),
      let parts = color.converted(to: space, intent: .defaultIntent, options: nil)?.components,
      parts.count == 4
    else { return nil }
    let count = alpha ? 4 : 3
    let bits = parts.prefix(count).reduce(0) { $0 << 8 | Int((min(max($1, 0), 1) * 255).rounded()) }
    let hex = String(bits, radix: 16)
    return "#" + String(repeating: "0", count: 2 * count - hex.count) + hex
  }
}
