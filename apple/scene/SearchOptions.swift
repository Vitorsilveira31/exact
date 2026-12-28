extension Snapshot {
  func searchOptions(_ id: UInt32) -> (titles: [String], enabled: [Bool], selected: Int) {
    let options = children(id)
    return (
      options.map { text($0) }, options.map(searchEnabled), searchIndex(options, text(id))
    )
  }

  private func searchEnabled(_ id: UInt32) -> Bool {
    // `inert(id)` is also true under a header that the native bar draws.
    (node(id)?.flags ?? 0) & (SceneFlag.disabled | SceneFlag.authoredInert) == 0
  }

  private func searchIndex(_ options: [UInt32], _ value: String) -> Int {
    options.firstIndex { option($0).value.utf8.elementsEqual(value.utf8) } ?? 0
  }

  // A native selection is a proposal. The app can defer it or publish no change.
  func searchChoice(_ id: UInt32, _ generation: UInt32, _ index: Int, restore: (Int) -> Void)
    -> String?
  {
    let options = children(id)
    let current = text(id)
    restore(searchIndex(options, current))
    guard acceptsTarget(id, generation: generation), options.indices.contains(index),
      searchEnabled(options[index])
    else { return nil }
    let value = option(options[index]).value
    return current.utf8.elementsEqual(value.utf8) ? nil : value
  }
}
