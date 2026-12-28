// LLP 1263.001 D2. Keep the fill and live children together as the safe area changes.
#if os(macOS)
  import AppKit
  typealias EdgeBox = SceneBoxView
  @available(macOS 26, *)
  private typealias NativeBackground = NSBackgroundExtensionView
#else
  import UIKit
  private func refreshGradient<T>(_: T) {}
  typealias EdgeBox = UIView
  @available(iOS 26, tvOS 26, visionOS 26, *)
  private typealias NativeBackground = UIBackgroundExtensionView
#endif

@available(iOS 26, tvOS 26, visionOS 26, macOS 26, *)
private final class BoxMirror: NativeBackground {
  var edges: UInt32 = 0 {
    didSet { if edges != oldValue { bind() } }
  }
  private var bindings: [NSLayoutConstraint] = []

  private func bind() {
    NSLayoutConstraint.deactivate(bindings)
    bindings = []
    guard edges != 0, let box = superview, let contentView else { return }
    bindings = bindEdgeBands(box, edges, self, contentView)
  }

  // A move of the box or of an ancestor drops the constraints to the old owner. UIKit still
  // reports them as active, so look for one where the present owner holds it.
  private func bindAgain() {
    guard let box = superview, let owner = edgeOwner(box), !bindings.isEmpty,
      !owner.constraints.contains(bindings[edges.trailingZeroBitCount])
    else { return }
    bind()
  }

  #if os(macOS)
    var translated = false
    private var drawnSize = CGSize.zero

    override func layout() {
      bindAgain()
      super.layout()
      // The box draws on the face, which gets its size only here.
      guard let face = contentView, let box = superview as? SceneBoxView,
        drawnSize != face.frame.size
      else { return }
      drawnSize = face.frame.size
      for child in face.subviews { child.frame = face.bounds }
      box.invalidateLayer()
      box.needsDisplay = true
    }

    override func viewDidMoveToWindow() {
      super.viewDidMoveToWindow()
      bind()
    }
  #else
    let children = UIView()

    override func layoutSubviews() {
      bindAgain()
      super.layoutSubviews()
      if let box = superview { refreshGradient(box) }
    }

    override func didMoveToWindow() {
      super.didMoveToWindow()
      bind()
    }
    override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
      let hit = sceneHit(children, children.convert(point, from: self), event)
      return hit === children ? nil : hit
    }
  #endif
}

// Clip the children at the padding edge. The border and gradient belong to the
// full box inside the reflection, outside that clip.
@MainActor func boxEdgeFace(_ box: EdgeView) -> EdgeView {
  if #available(macOS 26, iOS 26, tvOS 26, visionOS 26, *),
    let mirror = box.subviews.first as? BoxMirror, let face = mirror.contentView
  {
    return face
  }
  return box
}

#if !os(macOS)
  @MainActor func boxEdgeContent(_ box: UIView) -> UIView {
    if #available(iOS 26, tvOS 26, visionOS 26, *), let mirror = box.subviews.first as? BoxMirror {
      return mirror.children
    }
    return box
  }
#endif

@MainActor func applyBoxEdges(_ box: EdgeBox, _ edges: UInt32) {
  guard #available(iOS 26, tvOS 26, visionOS 26, macOS 26, *) else { return }
  if let mirror = box.subviews.first as? BoxMirror {
    mirror.edges = edges
    guard edges == 0 else { return }
    #if os(macOS)
      box.clearSurface()
      for child in mirror.contentView?.subviews ?? [] {
        if child === box.childContainer {
          for view in child.subviews { box.addSubview(view) }
          box.childContainer = nil
        } else {
          box.addSubview(child)
        }
      }
      box.translatesAutoresizingMaskIntoConstraints = mirror.translated
    #else
      for child in mirror.children.subviews { box.addSubview(child) }
    #endif
    mirror.removeFromSuperview()
    return
  }
  guard edges != 0 else { return }
  let mirror = BoxMirror()
  #if os(macOS)
    let face = SceneIdentifiedView(frame: box.bounds)
    let content = box.makeContent()
    content.translatesAutoresizingMaskIntoConstraints = true
    for view in [mirror, face, content] { view.setAccessibilityElement(false) }
    mirror.translated = box.translatesAutoresizingMaskIntoConstraints
    box.translatesAutoresizingMaskIntoConstraints = true
    box.clearSurface()
    box.layer?.masksToBounds = false
    box.layer?.mask = nil
  #else
    let face = UIView(frame: box.bounds)
    let content = mirror.children
    content.frame = box.bounds
    content.autoresizingMask = [.flexibleWidth, .flexibleHeight]
    content.tag = box.tag
    box.backgroundColor = nil
    box.layer.masksToBounds = false
    box.layer.mask = nil
    box.layer.cornerRadius = 0
  #endif
  mirror.automaticallyPlacesContentView = false
  mirror.translatesAutoresizingMaskIntoConstraints = false
  face.translatesAutoresizingMaskIntoConstraints = false
  mirror.contentView = face
  mirror.edges = edges
  let children = box.subviews
  // A child that leaves the window loses its focus, so the mirror enters first.
  box.addSubview(mirror)
  #if os(macOS)
    // A glass group already owns the child container.
    if content.superview == nil || content.superview === box { face.addSubview(content) }
    for child in children where child !== content {
      if isAppBackdropSubview(child) {
        face.addSubview(child, positioned: .below, relativeTo: face.subviews.first)
      } else {
        content.addSubview(child)
      }
    }
  #else
    face.addSubview(content)
    for child in children { content.addSubview(child) }
  #endif
}
