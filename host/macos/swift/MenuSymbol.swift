func macMenuSymbol(_ name: String) -> NSImage? {
  macTemplateIcon(name, 18)
    ?? symbolNamed(name) { NSImage(systemSymbolName: $0, accessibilityDescription: nil) }?
    .copy() as? NSImage
}

func macRowSymbol(_ snapshot: Snapshot, _ id: UInt32) -> (NSImage?, String) {
  for child in snapshot.children(id) where !snapshot.displayNone(child) {
    guard let source: ExactSceneImageSource = snapshot.row(child, .imagesource),
      source.kind == 2
    else { continue }
    let image = macMenuSymbol(snapshot.sideText(child, .imagesource))
    image?.isTemplate = true
    let label: ExactSceneLabel? = snapshot.row(child, .label)
    let alt = label == nil || snapshot.hiddenByAuthor(child) ? "" : snapshot.name(child)
    return (image, alt.trimmingCharacters(in: .whitespacesAndNewlines))
  }
  return (nil, "")
}
