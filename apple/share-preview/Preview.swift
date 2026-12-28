/// The element whose picture the share sheet shows in place of what it sends.
struct SharePreview {
  private(set) var node: UInt32?

  mutating func read(_ kind: UInt32, _ argument: UInt32) {
    if kind == 105 { node = argument }
  }
}
