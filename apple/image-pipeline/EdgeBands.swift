// LLP 1263.001 D2. A mirror shares its content's layout and the local owner's insets.
#if os(macOS)
  import AppKit
  typealias EdgeView = NSView
#else
  import UIKit
  typealias EdgeView = UIView
#endif

/// The nearest scroller or controller around the box, whose insets size the bands.
@inline(__always) @MainActor
func edgeOwner(_ box: EdgeView) -> EdgeView? {
  guard box.window != nil, var owner = box.superview else { return nil }
  #if os(macOS)
    while !(owner is NSScrollView), !(owner.nextResponder is NSViewController),
      owner !== box.window?.contentView, let parent = owner.superview
    {
      owner = parent
    }
  #else
    while !(owner is UIScrollView), !(owner.next is UIViewController),
      let parent = owner.superview
    {
      owner = parent
    }
  #endif
  return owner
}

@MainActor
func bindEdgeBands(_ box: EdgeView, _ edges: UInt32, _ background: EdgeView, _ content: EdgeView)
  -> [NSLayoutConstraint]
{
  guard let owner = edgeOwner(box) else { return [] }
  #if os(macOS)
    let top = owner.topAnchor
    let right = owner.rightAnchor
    let bottom = owner.bottomAnchor
    let left = owner.leftAnchor
  #else
    let frame = (owner as? UIScrollView)?.frameLayoutGuide
    let top = frame?.topAnchor ?? owner.topAnchor
    let right = frame?.rightAnchor ?? owner.rightAnchor
    let bottom = frame?.bottomAnchor ?? owner.bottomAnchor
    let left = frame?.leftAnchor ?? owner.leftAnchor
  #endif
  let safe = owner.safeAreaLayoutGuide
  func band(_ bit: UInt32, _ gap: NSLayoutDimension, _ inset: NSLayoutDimension)
    -> NSLayoutConstraint
  {
    edges & bit == 0 ? gap.constraint(equalToConstant: 0) : gap.constraint(equalTo: inset)
  }
  let bindings = [
    band(
      1, background.topAnchor.anchorWithOffset(to: box.topAnchor),
      top.anchorWithOffset(to: safe.topAnchor)),
    band(
      2, box.rightAnchor.anchorWithOffset(to: background.rightAnchor),
      safe.rightAnchor.anchorWithOffset(to: right)),
    band(
      4, box.bottomAnchor.anchorWithOffset(to: background.bottomAnchor),
      safe.bottomAnchor.anchorWithOffset(to: bottom)),
    band(
      8, background.leftAnchor.anchorWithOffset(to: box.leftAnchor),
      left.anchorWithOffset(to: safe.leftAnchor)),
    content.topAnchor.constraint(equalTo: box.topAnchor),
    content.rightAnchor.constraint(equalTo: box.rightAnchor),
    content.bottomAnchor.constraint(equalTo: box.bottomAnchor),
    content.leftAnchor.constraint(equalTo: box.leftAnchor),
  ]
  NSLayoutConstraint.activate(bindings)
  return bindings
}
