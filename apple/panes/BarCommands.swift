import UIKit

@MainActor func overflowCommands(_ buttons: [UIBarButtonItem]) -> [UIMenuElement] {
  buttons.compactMap { button in
    let title = button.title ?? button.accessibilityLabel ?? ""
    let action = UIAction(
      title: title, image: button.image, attributes: button.isEnabled ? [] : [.disabled]
    ) { [weak button] _ in
      guard let button, button.isEnabled else { return }
      button.primaryAction?.performWithSender(button, target: nil)
    }
    guard button.isEnabled, let menu = button.menu else { return action }
    let children = button.primaryAction == nil ? menu.children : [action] + menu.children
    return UIMenu(title: title, image: button.image, children: children)
  }
}

// More has no public bar button item to anchor a presentation.
@MainActor func barPopoverSource(_ item: UIBarButtonItem)
  -> UIPopoverPresentationControllerSourceItem
{
  if let owner = (item as? ProjectedBarButton)?.owner,
    projectedOverflow(owner.navigationItem).contains(item), let nav = owner.navigationController
  {
    return nav.navigationBar
  }
  if let owner = (item as? ProjectedBarButton)?.owner,
    let anchor = owner.navigationItem.anchor(for: item)
  {
    return anchor
  }
  return item
}
