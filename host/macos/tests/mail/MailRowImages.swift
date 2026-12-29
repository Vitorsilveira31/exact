/// Whether a row image is drawn again when its look changes, and reused otherwise.
@MainActor private func checkMailRowImages(_ window: NSWindow, _ scroll: SceneScrollView) {
  let sample = SceneTextView(frame: NSRect(x: 0, y: 0, width: 72.1, height: 24))
  sample.setFrameOrigin(scroll.contentView.documentVisibleRect.origin)
  scroll.flippedDoc.addSubview(sample)
  defer { sample.removeFromSuperview() }
  func bitmap(_ spacing: Float = 0, text: String = "Sample") -> CGImage {
    sample.configure(
      text: text, font: .systemFont(ofSize: 13), lightInk: 0xff00_00ff,
      darkInk: 0x0000_ffff, hasInk: true, alignment: .left, decoration: 0,
      spacing: spacing, lineHeight: nil, clamp: 1, ellipsis: false, whitespace: 0)
    sample.updateLayer()
    return sample.layer!.contents! as! CGImage
  }
  sample.appearance = NSAppearance(named: .aqua)
  let light = bitmap()
  precondition(bitmap() === light)
  sample.appearance = NSAppearance(named: .darkAqua)
  let dark = bitmap()
  precondition(!CFEqual(light.dataProvider!.data!, dark.dataProvider!.data!), "stale ink")
  sample.setFrameSize(NSSize(width: 72.2, height: 24))
  let wider = bitmap()
  precondition(wider !== dark, "fractional size change reused the old layout")
  precondition(bitmap(2) !== wider, "stale letter spacing")
  sample.resetForRecycle()
  precondition(sample.layer!.contents == nil && sample.accessibilityLabel() == "")
  sample.appearance = NSAppearance(named: .aqua)
  sample.setFrameSize(NSSize(width: 72.1, height: 24))
  let restored = bitmap()
  precondition(sample.accessibilityLabel() == "Sample")
  if macCoreOffMain {
    precondition(restored === light)
    // Keep the backing scale and text fixed while the window changes profile.
    let original = window.colorSpace
    func checkProfile(_ profile: NSColorSpace) {
      window.colorSpace = profile
      let image = bitmap()
      precondition(image.colorSpace == profile.cgColorSpace, "stale row color profile")
      precondition(bitmap() === image)
      let expected = packedNSColor(0xff00_00ff).usingColorSpace(profile)!
      let data = image.dataProvider!.data! as Data
      let pixel = stride(from: 0, to: data.count, by: 4).max { data[$0 + 3] < data[$1 + 3] }!
      let alpha = CGFloat(data[pixel + 3])
      precondition(alpha > 200)
      for (index, channel) in [
        expected.blueComponent, expected.greenComponent, expected.redComponent,
      ].enumerated() {
        precondition(abs(CGFloat(data[pixel + index]) - alpha * channel) <= 2, "wrong row ink")
      }
      sample.resetForRecycle()
      sample.appearance = NSAppearance(named: .aqua)
      precondition(bitmap() === image, "missed same-profile row reuse")
    }
    checkProfile(.sRGB)
    checkProfile(.displayP3)
    checkProfile(.sRGB)
    window.colorSpace = original
    // Use small images to reach the entry limit before the pixel budget.
    sample.setFrameSize(NSSize(width: 32, height: 14))
    scroll.rowImages = nil
    let oldest = bitmap(text: "0")
    let second = bitmap(text: "1")
    for n in 2...128 { _ = bitmap(text: String(n)) }
    precondition(bitmap(text: "1") === second)
    precondition(bitmap(text: "0") !== oldest)
    // One-off subjects must not displace a frequently drawn sender.
    let sender = bitmap(text: "Sender")
    for n in 0..<384 {
      _ = bitmap(text: "Subject \(n)")
      if n % 5 == 4 {
        precondition(bitmap(text: "Sender") === sender, "redrew a recurring sender")
      }
    }
    // A label that stops recurring must lose its second chance.
    for n in 0..<256 { _ = bitmap(text: "New \(n)") }
    precondition(bitmap(text: "Sender") !== sender, "held a stale sender indefinitely")
    // Hit every slot, then force a replacement with no cold slot left.
    scroll.rowImages = nil
    let full = (0..<128).map { bitmap(text: "Full \($0)") }
    for n in full.indices { precondition(bitmap(text: "Full \(n)") === full[n]) }
    _ = bitmap(text: "Another")
    precondition(bitmap(text: "Full 1") === full[1])
    precondition(bitmap(text: "Full 0") !== full[0])
    func checkBypass(_ text: String) {
      let image = bitmap(text: text)
      _ = bitmap(text: "other")
      precondition(bitmap(text: text) !== image)
    }
    let preview = String(repeating: "é", count: 32)
    let saved = bitmap(text: preview)
    _ = bitmap(text: "other")
    precondition(bitmap(text: preview) === saved)
    checkBypass(preview + "a")
    sample.setFrameSize(NSSize(width: 750, height: 32))
    let compact = bitmap(text: "Status #42")
    let fullWidth = Int(ceil(sample.bounds.width * sample.layer!.contentsScale))
    precondition(compact.width < fullWidth / 2, "short label allocated a full row")
    precondition(bitmap(text: "Status ✓").width == fullWidth)
    sample.setFrameSize(NSSize(width: 750, height: 320))
    checkBypass("oversized label")
  }
}
