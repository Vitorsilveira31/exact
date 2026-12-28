import AppKit

/// Offers the lists that `aria-details` names on the element that names them (LLP 1114.008).
@MainActor struct MacAccessDetails {
  private var owners = Set<UInt32>()
  private var elements: [UInt32: NSObject] = [:]

  /// Runs after a revision.
  mutating func applied(_ host: SessionView, _ revision: Revision) {
    owners.formUnion(revision.access_details.map(\.node))
    guard !owners.isEmpty, let scene = host.snapshot else { return }
    owners = owners.filter(scene.offersDetails)
    var next: [UInt32: (element: NSObject, details: [AXCustomContent])] = [:]
    for id in owners {
      guard let view = host.views[id],
        let element = NSAccessibility.unignoredDescendant(of: view) as? NSObject
      else { continue }
      next[id] = (element, scene.accessDetails(id))
    }
    // A recycled view can already belong to another owner, so clear before setting.
    for (id, element) in elements where next[id]?.element !== element {
      Self.replace([], on: element)
    }
    for (element, details) in next.values { Self.replace(details, on: element) }
    elements = next.mapValues(\.element)
  }

  /// AppKit's views and cells have the accessors of `AXCustomContentProvider`, but do not declare
  /// the protocol, so a cast to it fails.
  private static func replace(_ details: [AXCustomContent], on element: NSObject) {
    let setter = #selector(setter: AXCustomContentProvider.accessibilityCustomContent)
    guard element.responds(to: setter), !sameAccessDetails(held(element), details) else { return }
    element.perform(setter, with: details)
  }

  static func held(_ element: AnyObject) -> [AXCustomContent]? {
    element.accessibilityCustomContent as? [AXCustomContent]
  }
}
