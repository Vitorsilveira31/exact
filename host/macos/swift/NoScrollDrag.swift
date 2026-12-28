typealias MacScrollState = MacScrollReports
extension MacScrollReports {
  @inline(__always) var reports: MacScrollReports { self }
}
enum MacScrollDrag {
  @inline(__always) static func wheel(_: SceneScrollView, _: NSEvent) {}
  @inline(__always) static func live(_: SceneScrollView, _: NSEvent?) {}
  @inline(__always) static func arm(_: SceneScrollView) {}
  @inline(__always) static func interrupt(_: SceneScrollView) {}
  @inline(__always) static func discard(_: SceneScrollView) {}
  @discardableResult @inline(__always) static func moved(_: SceneScrollView) -> Bool { false }
  @inline(__always) static func finish(_: SceneScrollView, gliding: Bool = false) {}
}
