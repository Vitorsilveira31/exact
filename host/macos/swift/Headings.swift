import AppKit

/// The role that WebKit gives a heading. Its level is the value and its text is the title, so
/// VoiceOver finds it as a heading and reads the text once.
/// https://www.w3.org/TR/core-aam-1.2/#role-map-heading
private let axHeading = NSAccessibility.Role(rawValue: "AXHeading")

func headingRole(_: NSAccessibility.Role) -> NSAccessibility.Role { axHeading }
func isMacHeading(_ role: NSAccessibility.Role?) -> Bool { role == axHeading }

/// The level that `headMacText` stores as the value of a text.
func macHeadingLevel(_ stored: @autoclosure () -> Any?) -> Int? { stored() as? Int }

/// Call this after the view has its text and its name.
@MainActor func headMacText(_ view: NSView, _ snapshot: Snapshot, _ id: UInt32) {
  let row: ExactSceneHeading? = snapshot.row(id, .heading)
  // The reader of a selectable heading keeps its links, which are then children of the heading.
  (view as? SceneTextView).flatMap { MacParagraph.reader($0) }?.setAccessibilityElement(row == nil)
  guard row != nil || view.accessibilityTitle() != nil else { return }
  if view.accessibilityValue() is Int { view.setAccessibilityValue(nil) }
  view.setAccessibilityTitle(row == nil ? nil : view.accessibilityLabel())
  if let row { view.setAccessibilityValue(Int(row.level)) }
}

extension SceneBoxView {
  override func accessibilityValue() -> Any? {
    guard isMacHeading(axRole) else { return super.accessibilityValue() }
    let row: ExactSceneHeading? = enclosingSessionView()?.snapshot?.row(nodeId, .heading)
    return row.map { Int($0.level) }
  }

  /// The name follows a text inside without a change to this view.
  override func accessibilityTitle() -> String? {
    guard isMacHeading(axRole) else { return super.accessibilityTitle() }
    return enclosingSessionView()?.snapshot?.name(nodeId)
  }

  /// The title has said the plain texts. A link or a button stays a stop of its own.
  override func accessibilityChildren() -> [Any]? {
    let children = super.accessibilityChildren()
    guard isMacHeading(axRole) else { return children }
    return children?.filter {
      let role = ($0 as? any NSAccessibilityProtocol)?.accessibilityRole()
      return role != .staticText && role != .textArea
    }
  }
}
