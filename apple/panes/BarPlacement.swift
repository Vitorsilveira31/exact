import UIKit

let barPlacementMask: UInt32 = 3 << 23

// Attach ownership to the provider so a module can replace it independently.
private var overflowKey: UnsafeRawPointer {
  unsafeBitCast(ProjectedBarButton.self, to: UnsafeRawPointer.self)
}

@MainActor func projectedOverflow(_ bar: UINavigationItem) -> [UIBarButtonItem] {
  guard let provider = bar.additionalOverflowItems else { return [] }
  return objc_getAssociatedObject(provider, overflowKey) as? [UIBarButtonItem] ?? []
}

@MainActor func installBarPlacements(
  _ bar: UINavigationItem, _ pinned: [UIBarButtonItem], _ overflow: [UIBarButtonItem]
) {
  if !pinned.isEmpty || bar.pinnedTrailingGroup?.barButtonItems.first is ProjectedBarButton {
    bar.pinnedTrailingGroup =
      pinned.isEmpty
      ? nil : UIBarButtonItemGroup(barButtonItems: pinned, representativeItem: nil)
  }
  if overflow.isEmpty {
    if !projectedOverflow(bar).isEmpty { bar.additionalOverflowItems = nil }
    return
  }
  let provider = UIDeferredMenuElement.uncached { complete in
    complete(overflowCommands(overflow))
  }
  objc_setAssociatedObject(provider, overflowKey, overflow, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  bar.additionalOverflowItems = provider
}
