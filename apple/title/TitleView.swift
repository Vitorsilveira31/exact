import UIKit

/// A view of the host in place of a page's title.
@MainActor protocol ProjectedTitle: UIView {
  /// What a module had put there.
  var previous: UIView? { get set }
}

/// A page has one title view. The host's views take turns in it, and the last one gives back
/// what it found.
@MainActor func setTitleView(_ item: UINavigationItem, _ view: (any ProjectedTitle)?) {
  let current = item.titleView as? any ProjectedTitle
  guard view !== current else { return }
  let previous = current == nil ? item.titleView : current?.previous
  current?.previous = nil
  view?.previous = previous
  item.titleView = view ?? previous
}
