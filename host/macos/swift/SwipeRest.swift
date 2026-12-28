/// Core compares the offset at which a row came to rest with the place of its content
/// (LLP 1263.004 D14). A drag moves the clip in steps, and none of them is a rest.
extension MacSwipe {
  var moving: Bool { drag != nil }

  /// `placed` is the generation of a row whose actions or content changed. Layout moves its clip
  /// without a report, or closes it where it stands.
  func rest(_ scroll: SceneScrollView, placed: UInt32? = nil) {
    if let placed { scroll.movedGeneration = placed }
    // A drag can end where its last step left the clip, and then no move follows to report.
    guard scroll.movedGeneration != nil else { return }
    scroll.host?.enqueueMacScroll(scroll, allowQuiet: false, interactive: false)
  }
}
