extension SessionView {
  /// The commands of an action to the document in an `iframe` (LLP 1253.002 D4 and D7).
  func documentCommand(_ kind: UInt32, _ node: UInt32) {
    let reader = views[node] as? ExactWebViewReader
    if kind == 89 { reader?.reload() } else { reader?.openFind() }
  }
}
