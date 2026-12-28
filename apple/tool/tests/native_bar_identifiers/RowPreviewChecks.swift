import UIKit

struct Revision {
  struct Header { let whole = 0 }
  let header = Header()
  let replaces: [(from: UInt32, node: UInt32)]
  let nodes: [ExactSceneNode]
  let children = UnsafeBufferPointer<UInt32>(start: nil, count: 0)
}

extension SessionView {
  func independentPaint(_ id: UInt32) -> CALayer? {
    layers[id]?.superlayer === views[id]?.layer ? nil : layers[id]
  }
  func resetRecycledAccess(_ id: UInt32, _ view: UIView) {}
  func resetRecycledHover(_ view: UIView) {}
  func resetRecycledColourScope(_ id: UInt32, _ view: UIView) {}
  func resetRecycledGesture(_ view: UIView) {}
  func resetRecycledGlyphText(_ view: UIView) {}
  func isPoolableView(_ t: UIView.Type) -> Bool { true }
  func canPoolLayer(_ layer: CALayer) -> Bool { true }
  func viewShapeFlags() -> UInt32 { 0 }
  func resetRecycledImage(_ id: UInt32, _ view: UIView, next: UInt32) {}
  func resetRecycledScroll(_ id: UInt32, _ view: UIView) {}
  func resetRecycledButton(_ view: UIView) {}
  func resetRecycledVector(_ id: UInt32, _ view: UIView) {}
  func resetRecycledInput(_ id: UInt32, _ view: UIView) {}
  func detachRecycledLayer(_ id: UInt32) -> CALayer? { nil }
  func adoptRecycledTestIdentifier(_ id: UInt32, _ v: UIView) {}
  func worked(_ key: String, _ id: UInt32) {}
  func adoptRecycledLayer(_ id: UInt32, _ l: CALayer) {}
}

extension Test {
  @MainActor static func checkRowPaint(
    _ host: SessionView, _ row: UIView, _ neighbour: UIButton,
    highlight: () -> UITargetedPreview?, dismiss: () -> UITargetedPreview?
  ) {
    // A border or colour scope moves the fill beside the view. UIKit can
    // show the preview without its visiblePath for part of the transition.
    let paint = CALayer()
    paint.frame = row.frame
    let section = row.superview!
    section.layer.insertSublayer(paint, below: row.layer)
    host.layers[11] = paint
    func artwork(_ preview: UITargetedPreview?, _ channel: Int) {
      guard let preview, preview.view === row, row.layer.sublayers?.first?.contents != nil else {
        check(false, "the preview left the sibling paint behind")
        return
      }
      defer { withExtendedLifetime(preview) {} }
      check(
        row.layer.sublayers!.first!.zPosition <= neighbour.layer.zPosition,
        "the fill obscured the button")
      check(preview.parameters.backgroundColor == .clear, "the platter duplicated the fill")
      let bitmap = CGContext(
        data: nil, width: 300, height: 60, bitsPerComponent: 8, bytesPerRow: 1200,
        space: CGColorSpaceCreateDeviceRGB(),
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
      bitmap.translateBy(x: 0, y: 60)
      bitmap.scaleBy(x: 1, y: -1)
      row.layer.render(in: bitmap)
      let pixels = bitmap.data!.assumingMemoryBound(to: UInt8.self)
      check(pixels[4 * (300 + 1) + 3] == 0, "the artwork lost its corner")
      check(pixels[4 * (30 * 300 + 150) + channel] > 250, "the artwork lost the current fill")
    }
    let layers = row.layer.sublayers
    autoreleasepool {
      paint.backgroundColor = UIColor.blue.cgColor
      let original = highlight()
      artwork(original, 2)
      paint.backgroundColor = UIColor.red.cgColor
      let separator = CALayer()
      row.layer.insertSublayer(separator, at: 0)
      withExtendedLifetime(original) {
        let returning = dismiss()
        check(
          row.layer.sublayers?.count == layers!.count + 2 && separator.superlayer === row.layer,
          "the returning row kept the old preview layer")
        artwork(returning, 0)
      }
      separator.removeFromSuperlayer()
    }
    check(row.layer.sublayers == layers, "the preview left a fill on the row")
    check(
      row.superview === section && host.views[8]?.superview === row,
      "the preview moved live content")
    row.alpha = 0.75
    paint.backgroundColor = UIColor.blue.withAlphaComponent(0.5).cgColor
    paint.borderWidth = 4
    paint.borderColor = UIColor.red.withAlphaComponent(0.5).cgColor
    row.layer.insertSublayer(paint, at: 0)
    let nested = row.layer.sublayers
    for preview in [highlight(), dismiss()] {
      check(
        preview?.view === row && row.layer.sublayers == nested,
        "the translucent row drew its fill and border twice")
    }
    row.alpha = 1
    paint.removeFromSuperlayer()
    host.layers[11] = nil
    row.layer.backgroundColor = UIColor.red.cgColor
    check(
      highlight()?.view === row && dismiss()?.view === row
        && highlight()?.parameters.backgroundColor == .clear
        && dismiss()?.parameters.backgroundColor == .clear, "the preview painted the row twice")
  }

  @MainActor static func checkRowReuse(
    _ host: SessionView, _ scene: Snapshot, _ link: LinkMenu, _ next: UIContextMenuConfiguration,
    _ row: UIView, _ neighbour: UIButton
  ) {
    final class Dismissal: NSObject, UIContextMenuInteractionAnimating {
      let previewViewController: UIViewController? = nil
      var finish: (() -> Void)?
      func addAnimations(_ animations: @escaping () -> Void) {}
      func addCompletion(_ completion: @escaping () -> Void) { finish = completion }
    }
    let animator = Dismissal()
    host.contextMenuInteraction(link, willEndFor: next, animator: animator)
    check(menuHoldsRow(host, neighbour), "dismissal released the button before the portal closed")
    host.views[9] = neighbour
    let revision = Revision(
      replaces: [(11, 40), (9, 41)],
      nodes: [ExactSceneNode(node: 40), ExactSceneNode(node: 41)])
    func pairs() -> RowRecyclePlan { host.prepareRowRecycle(scene, revision, [11, 9]) }
    let held = pairs()
    check(host.detachRecycledViews(held).isEmpty, "the recycler detached a lifted view")
    check(held.isEmpty, "the recycler paired a lifted view")
    check(
      !host.poolRemovedView(11, row) && !host.poolRemovedView(9, neighbour),
      "the pool accepted a lifted view")
    animator.finish?()
    let detached = host.detachRecycledViews(pairs())
    check(
      detached.count == 2 && detached[0].view === row && detached[1].view === neighbour,
      "a dismissed row could not be paired")
    let section = row.superview!
    check(
      host.poolRemovedView(11, row) && host.poolRemovedView(9, neighbour),
      "a dismissed row could not be pooled")
    check(
      host.takePooledView(UIView.self) === row && host.takePooledView(UIButton.self) === neighbour,
      "the pool lost the released views")
    section.addSubview(row)
    host.views[11] = row
    check(!menuHoldsRow(host, row), "a dismissed row remained reserved")
  }
}
