import CryptoKit
import UIKit

@MainActor func attachRowRecycleChecks(_ host: SessionView) {
  if host.probe == nil { host.probe = Pager(host) }
}

// Keep objects alive through the comparison so the allocator cannot reuse an address.
@MainActor private struct Inventory {
  var views = [UIView: String]()
  var layers = [CALayer: String]()
  var gestures = [UIGestureRecognizer: String]()
  var labels = [UILabel: String]()

  init(_ host: UIScrollView) {
    var pending = [host as UIView]
    while let view = pending.popLast() {
      pending += view.subviews
      views[view] =
        "\(view.tag) \(view.frame) \(view.isHidden) \(view.alpha) \(view.superview.map(ObjectIdentifier.init) as Any)"
      if let label = view as? UILabel {
        labels[label] =
          "\(label.text ?? "") \(label.font.fontName) \(label.font.pointSize) \(label.bounds.size)"
        views[view]! += labels[label]!
      }
      for gesture in view.gestureRecognizers ?? [] {
        gestures[gesture] =
          "\(gesture.state.rawValue) \(gesture.isEnabled) \(ObjectIdentifier(view))"
      }
    }
    var painting = [host.layer]
    while let layer = painting.popLast() {
      painting += layer.sublayers ?? []
      layers[layer] =
        "\(layer.frame) \(layer.bounds) \(layer.backgroundColor as Any) \(layer.opacity) \(layer.superlayer.map(ObjectIdentifier.init) as Any)"
    }
  }

  func changes(_ now: Inventory) -> [String: [Int]] {
    func count<K>(_ a: [K: String], _ b: [K: String]) -> [Int] {
      let kept = Set(a.keys).intersection(b.keys)
      return [b.count - kept.count, a.count - kept.count, kept.filter { a[$0] != b[$0] }.count]
    }
    return [
      "view": count(views, now.views), "layer": count(layers, now.layers),
      "label": count(labels, now.labels), "gesture": count(gestures, now.gestures),
    ]
  }
}

@MainActor final class Pager {
  weak var host: SessionView?
  var work = [String: Int]()
  private var observer: CFRunLoopObserver?
  private var steps = [(String, Int)]()
  private var rows = [[String: Any]]()
  private var before: Inventory?
  private var faults = [String]()
  private let late = CommandLine.arguments.contains("--late")

  init(_ host: SessionView) {
    self.host = host
    if late { steps.append(("delay", 0)) }
    steps.append(("initial", 0))
    for i in 1...90 {
      steps.append(("land", i))
      if late { steps.append(("load", i)) }
    }
    steps.append(("land", 89))
    if late { steps.append(("load", 89)) }
    steps += [("first", 88), ("fast", 87)]
    if late { steps.append(("load", 87)) }
    steps.append(("turn", 87))
    observer = CFRunLoopObserverCreateWithHandler(
      nil, CFRunLoopActivity.beforeWaiting.rawValue, true, 2_000_000
    ) { [weak self] _, _ in self?.advance() }
    CFRunLoopAddObserver(CFRunLoopGetMain(), observer, .commonModes)
  }

  private var checked = false

  func inspect(_ host: SessionView, _ removed: [UInt32], _ revision: Revision) {
    guard !checked, !removed.isEmpty, !CommandLine.arguments.contains("--original"),
      let scene = host.snapshot
    else { return }
    let plan = host.prepareRowRecycle(scene, revision, removed)
    guard let box = plan.first(where: { host.views[$0.old] is SceneBox }),
      let view = host.views[box.old],
      let list = plan.first(where: { host.views[$0.old] is UIScrollView }),
      let port = host.views[list.old] as? UIScrollView
    else { return }
    checked = true
    if !host.prepareRowRecycle(scene, revision, removed.filter { $0 != box.old }).isEmpty {
      faults.append("accepted an incomplete subtree")
    }
    func reject(_ state: String) {
      if host.canMovePageView(view, box.old) { faults.append("accepted " + state) }
    }
    view.accessibilityIdentifier = "leaving"
    reject("an identifier")
    view.accessibilityIdentifier = nil
    view.isAccessibilityElement = true
    reject("an accessibility element")
    view.isAccessibilityElement = false
    view.accessibilityElements = [UIAccessibilityElement(accessibilityContainer: view)]
    reject("accessibility children")
    view.accessibilityElements = nil
    let traits = view.accessibilityTraits
    view.accessibilityTraits.insert(.selected)
    reject("a selection")
    view.accessibilityTraits = traits
    let tap = UITapGestureRecognizer()
    view.addGestureRecognizer(tap)
    reject("a gesture")
    view.removeGestureRecognizer(tap)
    let animation = CABasicAnimation(keyPath: "opacity")
    animation.duration = 30
    view.layer.add(animation, forKey: "leaving")
    reject("an animation")
    view.layer.removeAnimation(forKey: "leaving")
    view.layer.contents =
      UIGraphicsImageRenderer(size: CGSize(width: 1, height: 1)).image { _ in }.cgImage
    reject("a raster")
    view.layer.contents = nil
    if host.canMovePageView(UIImageView(), box.old) || host.canMovePageView(UIControl(), box.old) {
      faults.append("accepted an image or control")
    }
    let label = port.accessibilityLabel
    port.accessibilityLabel = "leaving"
    if host.canMovePageView(port, list.old) { faults.append("accepted a named list") }
    port.accessibilityLabel = label
    let delegate = port.delegate
    port.delegate = nil
    port.contentOffset.y = 10
    if host.canMovePageView(port, list.old) { faults.append("accepted a displaced list") }
    port.contentOffset = .zero
    port.delegate = delegate
  }

  private var requestedPortrait = false
  private var pending = false

  private func advance() {
    guard !pending, let host, host.window != nil, host.acknowledgement == nil,
      let scroll = host.views.values.compactMap({ $0 as? UIScrollView })
        .first(where: { $0.contentSize.width > 30000 })
    else { return }
    if rows.isEmpty, faults.isEmpty {
      if host.bounds.width > host.bounds.height {
        if !requestedPortrait {
          requestedPortrait = true
          host.window?.windowScene?.requestGeometryUpdate(.iOS(interfaceOrientations: .portrait)) {
            self.faults.append($0.localizedDescription)
          }
        }
        return
      }
      guard host.window?.rootViewController?.transitionCoordinator == nil else { return }
    }
    if steps.first?.0 == "turn", before != nil, faults.isEmpty {
      guard host.bounds.width > host.bounds.height,
        host.window?.rootViewController?.transitionCoordinator == nil
      else { return }
    }
    if let before {
      let (action, page) = steps.removeFirst()
      host.layoutIfNeeded()
      let delta = before.changes(Inventory(scroll))
      if action == "turn" {
        work["width"] = Int(host.bounds.width)
        work["height"] = Int(host.bounds.height)
        work["scale"] = Int(scroll.traitCollection.displayScale)
      }
      let format = UIGraphicsImageRendererFormat()
      format.scale = scroll.traitCollection.displayScale
      let image = UIGraphicsImageRenderer(size: scroll.bounds.size, format: format).image {
        $0.cgContext.translateBy(x: -scroll.bounds.minX, y: -scroll.bounds.minY)
        scroll.layer.render(in: $0.cgContext)
      }
      let pixels = image.cgImage!.dataProvider!.data! as Data
      let labels = host.views.values.compactMap { ($0 as? UILabel)?.text }
      if !labels.contains("Page \(page)") || scroll.contentOffset.x != CGFloat(page * 360) {
        faults.append("\(action) \(page) has \(scroll.contentOffset.x) \(labels.prefix(3))")
      }
      rows.append([
        "step": action, "page": page, "objects": delta, "work": work,
        "layouts": StyledTextMeasurer.shared.layouts,
        "pixels": Data(SHA256.hash(data: pixels)).base64EncodedString(),
        "nodes": host.snapshot!.all.count,
      ])
      self.before = nil
    }
    guard let (action, page) = steps.first else {
      CFRunLoopObserverInvalidate(observer)
      let report: [String: Any] = ["rows": rows, "faults": faults, "checked": checked]
      let url = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
      try! JSONSerialization.data(withJSONObject: report).write(
        to: url.appendingPathComponent("pager.json"), options: .atomic)
      return
    }
    pending = true
    DispatchQueue.main.async {
      self.before = Inventory(scroll)
      self.work = [:]
      StyledTextMeasurer.shared.layouts = 0
      func land(_ i: Int) {
        if action != "fast" { host.scrollViewWillBeginDragging(scroll) }
        scroll.contentOffset.x = CGFloat(i * 360)
        host.scrollViewDidEndDecelerating(scroll)
      }
      switch action {
      case "load", "delay":
        let buttons = host.views.values.compactMap { $0 as? UIButton }.sorted {
          $0.frame.minY < $1.frame.minY
        }
        let button = buttons[action == "delay" ? 0 : 1]
        host.controlPress(button, value: "")
      case "land", "fast": land(page)
      case "first":
        land(page)
        host.scrollViewWillBeginDragging(scroll)
      case "turn":
        host.window?.windowScene?.requestGeometryUpdate(
          .iOS(interfaceOrientations: .landscapeRight)
        ) {
          self.faults.append($0.localizedDescription)
        }
      default: break
      }
      DispatchQueue.main.async { self.pending = false }
    }
  }
}
