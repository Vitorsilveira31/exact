import Foundation

struct FieldLimit {
  let units: Int
  let events: UInt32

  func fitting(_ text: String, _ room: Int) -> String {
    guard room > 0 else { return "" }
    let source = text as NSString
    guard source.length > room else { return text }
    if let prefix = graphemePrefix(text, room, events) { return prefix }
    let splitsPair = (0xDC00...0xDFFF).contains(source.character(at: room))
    return source.substring(to: splitsPair ? room - 1 : room)
  }
}

// Only a product that requests grapheme boundaries links the UInt32 overload.
@inline(__always) private func graphemePrefix<T>(_ text: String, _ room: Int, _ events: T)
  -> String?
{
  nil
}
