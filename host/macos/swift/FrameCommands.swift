import Foundation

/// The commands of an action to the document in an `iframe` (LLP 1253.002 D4).
struct MacFrameCommands {
  private var target: UInt32 = 0
  private var text = Data()

  @MainActor mutating func apply(_ host: SessionView, _ kind: UInt32, _ word: UInt32) {
    switch kind {
    case 86:
      target = word
      text.removeAll()
    case 87: withUnsafeBytes(of: word.littleEndian) { text.append(contentsOf: $0) }
    case 88:
      let post = String(decoding: text.prefix(Int(word)), as: UTF8.self)
      (host.views[target] as? ExactWebViewReader)?.post(post)
      text.removeAll()
    case 89: (host.views[word] as? ExactWebViewReader)?.reload()
    default: (host.views[word] as? ExactWebViewReader)?.openFind()
    }
  }
}
