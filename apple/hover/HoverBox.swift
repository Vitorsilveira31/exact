import UIKit

/// The numbers of a `HoverEvent`: the box of an element, or the part of an inline element under
/// the pointer, from the viewport, and 1 for a pencil. Only a pencil hovers at a distance.
@MainActor func hoverBox(
  _ host: SessionView, _ view: UIView, _ sample: UIHoverGestureRecognizer, _ part: CGRect?
) -> String {
  // A modal has a window of its own.
  let box = view.convert(part ?? view.bounds, to: host.window === view.window ? host : nil)
  // The system tells of a pencil above the screen from 16.1 on.
  var pencil = false
  if #available(iOS 16.1, *) { pencil = sample.zOffset > 0 }
  return "\(box.minX),\(box.minY),\(box.width),\(box.height),\(pencil ? 1 : 0)"
}
