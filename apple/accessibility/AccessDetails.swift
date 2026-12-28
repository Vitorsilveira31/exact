import Accessibility
import ObjectiveC
import UIKit

/// Offers the lists that `aria-details` names on the element that names them (LLP 1114.008).
@MainActor private final class AccessDetails {
  static let key = unsafeBitCast(AccessDetails.self, to: UnsafeRawPointer.self)

  private var owners = Set<UInt32>()
  private var elements: [UInt32: NSObject] = [:]

  static func held(by host: SessionView) -> AccessDetails? {
    objc_getAssociatedObject(host, key) as? AccessDetails
  }

  func bind(_ host: SessionView, adding rows: [UInt32] = []) {
    owners.formUnion(rows)
    guard !owners.isEmpty, let scene = host.snapshot else { return }
    owners = owners.filter(scene.offersDetails)
    var next: [UInt32: (element: NSObject, details: [AXCustomContent])] = [:]
    for id in owners {
      guard let element: NSObject = host.views[id] ?? host.accessObjects[id]?.1 else { continue }
      next[id] = (element, scene.accessDetails(id))
    }
    // A recycled view can already belong to another owner, so clear before setting.
    for (id, element) in elements where next[id]?.element !== element {
      Self.replace([], on: element)
    }
    for (element, details) in next.values { Self.replace(details, on: element) }
    elements = next.mapValues(\.element)
  }

  private static func replace(_ details: [AXCustomContent], on element: NSObject) {
    guard let provider = element as? AXCustomContentProvider,
      !sameAccessDetails(provider.accessibilityCustomContent, details)
    else { return }
    provider.accessibilityCustomContent = details
  }

  fileprivate static func stored(_ element: NSObject) -> [AXCustomContent]? {
    objc_getAssociatedObject(element, key) as? [AXCustomContent]
  }

  fileprivate static func store(_ details: [AXCustomContent]?, _ element: NSObject) {
    objc_setAssociatedObject(element, key, details, .OBJC_ASSOCIATION_COPY_NONATOMIC)
  }
}

// UIKit asks its elements for details and has no place to keep them. The views belong to many
// classes, most of them UIKit's own.
// swift-format-ignore: AvoidRetroactiveConformances
extension UIView: @retroactive AXCustomContentProvider {
  public var accessibilityCustomContent: [AXCustomContent]! {
    get { AccessDetails.stored(self) }
    set { AccessDetails.store(newValue, self) }
  }
}

// swift-format-ignore: AvoidRetroactiveConformances
extension UIAccessibilityElement: @retroactive AXCustomContentProvider {
  public var accessibilityCustomContent: [AXCustomContent]! {
    get { AccessDetails.stored(self) }
    set { AccessDetails.store(newValue, self) }
  }
}

/// Runs after each scene that UIKit shows.
@MainActor func refreshAccessDetails(_ host: SessionView, _ revision: Revision) {
  let rows = revision.access_details.map(\.node)
  if let held = AccessDetails.held(by: host) { return held.bind(host, adding: rows) }
  guard !rows.isEmpty else { return }
  let details = AccessDetails()
  objc_setAssociatedObject(host, AccessDetails.key, details, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  details.bind(host, adding: rows)
}

/// Runs when VoiceOver has asked for the tree, which makes the elements of text that has no view.
@MainActor func refreshAccessDetails(_ host: SessionView) {
  AccessDetails.held(by: host)?.bind(host)
}
