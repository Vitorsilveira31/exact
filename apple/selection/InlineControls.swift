import UIKit

@MainActor
func inlineTextType(_ host: SessionView, _ node: ExactSceneNode, _ type: UIView.Type) -> UIView.Type
{
  guard node.kind == SceneKind.text.rawValue, let scene = host.snapshot else { return type }
  if node.flags & SceneFlag.pressable != 0,
    scene.node(scene.parent(node.node))?.kind == SceneKind.text.rawValue
  {
    return InlineControl.self
  }
  let holds = !scene.children(node.node).isEmpty || holdsAtomControls(scene, node.node)
  return type is UILabel.Type && holds ? InlineLabel.self : type
}

/// The part of a control in the line under the pointer.
@MainActor func inlineBox(
  _ host: SessionView, _ view: UIView, _ pointer: UIGestureRecognizer
) -> CGRect? {
  let point = pointer.location(in: view)
  guard let control = view as? InlineControl,
    let line = control.fragments.first(where: { $0.contains(point) })
  else { return nil }
  return lineBox(control.fragments, line, host.snapshot, UInt32(control.tag))
}

/// Keeps the touch point of a control in a paragraph. Its frame also spans words between the lines
/// of its own, so the point is in its first line.
@MainActor func keepInlineTouch(_ view: NSObject, _ point: [CGFloat]?) -> Bool {
  guard let control = view as? InlineControl else { return false }
  control.touch = point
  return true
}

/// The box of an inline element in one line, from its parts, with its border above and below.
@MainActor func lineBox(_ parts: [CGRect], _ line: CGRect, _ scene: Snapshot?, _ id: UInt32)
  -> CGRect
{
  let near = parts.filter { $0.minY < line.maxY && $0.maxY > line.minY }
  var box = near.reduce(CGRect.null) { $0.union($1) }
  if let edges: ExactScenePaint = scene?.row(id, .paint) {
    box.origin.y -= CGFloat(edges.top)
    box.size.height += CGFloat(edges.top + edges.bottom)
  }
  return box
}

// A paragraph with a symbol inside it links the concrete overload.
@inline(__always) private func laySymbols<T>(
  _: T, _: NSAttributedString, _: (NSAttributedString.Key, UInt32, NSRange) -> [CGRect]
) {}

// Pills that hear a press link the concrete overloads.
@inline(__always) private func holdsAtomControls<T>(_: T, _: UInt32) -> Bool { false }
@inline(__always) private func layAtoms<T>(_: some UIView, _: T) -> [CGRect] { [] }
@inline(__always) private func isAtomControl(_: some UIView) -> Bool { false }

// A control named by styled descendants speaks the same collapsed runs as its paragraph.
@MainActor func nameInlineControl(_ host: SessionView, _ id: UInt32) {
  _ = inlineParagraph(host, id, nil, nil, .natural, false, host.textStyle(id)?.whitespace ?? 0)
}

func isInlineLabel(_ view: UIView) -> Bool { view is InlineLabel }
@MainActor func truncatedControl(_ view: UIView?) -> Bool {
  (view as? InlineControl)?.fragments.isEmpty == true
}

// The paragraph paints the glyphs. Its controls own only input and accessibility.
final class InlineControl: SceneControlBase {
  weak var paragraph: UIView?
  override var frame: CGRect {
    didSet {
      // A retained revision may restore the empty scene box below an intermediate span.
      if frame.isEmpty && !fragments.isEmpty { paragraph?.setNeedsLayout() }
    }
  }

  override var isAccessibilityElement: Bool {
    get { !fragments.isEmpty && super.isAccessibilityElement }
    set { super.isAccessibilityElement = newValue }
  }

  // Automation can also descend the label's subviews by identifier.
  override var accessibilityIdentifier: String? {
    get { fragments.isEmpty ? nil : super.accessibilityIdentifier }
    set { super.accessibilityIdentifier = newValue }
  }

  var fragments: [CGRect] = []
  /// A share of the width and an offset, then the same of the height.
  var touch: [CGFloat]?

  override func point(inside point: CGPoint, with event: UIEvent?) -> Bool {
    fragments.contains { $0.contains(point) }
  }

  override var accessibilityPath: UIBezierPath? {
    get {
      guard fragments.count > 1 else { return super.accessibilityPath }
      let path = UIBezierPath()
      for rect in fragments { path.append(UIBezierPath(rect: rect)) }
      return UIAccessibility.convertToScreenCoordinates(path, in: self)
    }
    set { super.accessibilityPath = newValue }
  }

  override var accessibilityActivationPoint: CGPoint {
    get {
      guard let line = fragments.first else { return super.accessibilityActivationPoint }
      let rect = UIAccessibility.convertToScreenCoordinates(line, in: self)
      let point = touch ?? [0.5, 0, 0.5, 0]
      return CGPoint(
        x: rect.minX + rect.width * point[0] + point[1],
        y: rect.minY + rect.height * point[2] + point[3])
    }
    set { super.accessibilityActivationPoint = newValue }
  }

  override func accessibilityActivate() -> Bool {
    guard isEnabled, isUserInteractionEnabled, !fragments.isEmpty, window != nil else {
      return false
    }
    sendActions(for: .touchUpInside)
    return true
  }
}

final class InlineLabel: TypographyLabel {
  override var attributedText: NSAttributedString? {
    didSet { setNeedsLayout() }
  }

  // UIKit probes the whole paragraph for accessibility. Only control glyphs take touches.
  override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
    guard isUserInteractionEnabled, !isHidden, alpha > 0.01 else { return nil }
    for child in subviews.reversed()
    where child is InlineControl || child is InlineLabel || isAtomControl(child) {
      if let hit = child.hitTest(child.convert(point, from: self), with: event) { return hit }
    }
    return nil
  }

  // UIKit can return a child anywhere inside its frame, even outside its path.
  @available(iOS 18.0, *)
  override func accessibilityHitTest(_ point: CGPoint, event: UIEvent?) -> Any? {
    guard !exclusions.isEmpty, isAccessibilityElement, bounds.contains(point) else {
      return super.accessibilityHitTest(point, event: event)
    }
    if let control = hitTest(point, with: event), control.isAccessibilityElement { return control }
    return self
  }

  // Leave each control's visible fragments out of the paragraph highlight.
  private var exclusions = [CGRect]()

  override var accessibilityPath: UIBezierPath? {
    get {
      guard !exclusions.isEmpty else { return super.accessibilityPath }
      let path = UIBezierPath(rect: accessibilityFrame)
      for rect in exclusions {
        path.append(
          UIBezierPath(rect: UIAccessibility.convertToScreenCoordinates(rect, in: self)).reversing()
        )
      }
      return path
    }
    set { super.accessibilityPath = newValue }
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    // Only the outer label has a layout. Intermediate spans can have zero bounds.
    guard !(superview is InlineLabel), !isGlyphText(superview) else { return }
    let text = attributedText ?? NSAttributedString()
    exclusions.removeAll(keepingCapacity: true)
    exclusions.append(contentsOf: layAtoms(self, text))
    var held: SelectionLayout?
    laySymbols(self, text) { _, _, range in
      let layout = held ?? SelectionLayout(self, text)
      held = layout
      return layout.rectangles(range).filter { $0.intersects(self.bounds) }
    }
    exclusions += placeControls(self) {
      let layout = SelectionLayout(self, text)
      var words: [(CGRect, UInt32)] = []
      text.enumerateAttribute(inlineTarget, in: NSRange(location: 0, length: text.length)) {
        value, range, _ in
        guard let id = (value as? NSNumber)?.uint32Value else { return }
        words += layout.rectangles(range).map { ($0, id) }
      }
      return words
    }
  }
}

// A shaped paragraph links the concrete overload.
@inline(__always) private func isGlyphText<T: UIView>(_: T?) -> Bool { false }

/// Gives each control in a paragraph the visible part of its words, and returns all of these parts.
@MainActor func placeControls(_ paragraph: UIView, _ words: () -> [(CGRect, UInt32)]) -> [CGRect] {
  var controls: [InlineControl] = []
  var pending = paragraph.subviews
  while let child = pending.popLast() {
    if let control = child as? InlineControl {
      controls.append(control)
    } else if child is InlineLabel {
      pending.append(contentsOf: child.subviews)
    }
  }
  let words = controls.isEmpty ? [] : words()
  return controls.flatMap { control in
    let rects = words.filter { Int($0.1) == control.tag }
      .map { $0.0.intersection(paragraph.bounds) }.filter { !$0.isEmpty }
    let box = rects.reduce(CGRect.null) { $0.union($1) }
    let frame = box.isNull ? .zero : paragraph.convert(box, to: control.superview)
    control.paragraph = paragraph
    if control.frame != frame { control.frame = frame }
    control.fragments = rects.map { paragraph.convert($0, to: control) }
    return rects
  }
}
