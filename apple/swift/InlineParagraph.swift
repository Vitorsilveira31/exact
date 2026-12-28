import UIKit

@MainActor
func paragraphOwner(_ host: SessionView, _ id: UInt32) -> Bool {
  host.snapshot.map { !paragraphChildren($0, id).isEmpty } ?? false
}

@MainActor
private func paragraphChildren(_ snapshot: Snapshot, _ id: UInt32) -> [UInt32] {
  guard let node = snapshot.node(id), node.kind == SceneKind.text.rawValue,
    node.flags & SceneFlag.pressable != 0
      || snapshot.node(snapshot.parent(id))?.kind != SceneKind.text.rawValue
  else { return [] }
  return snapshot.children(id)
}

@inline(__always) private func truncatedControl<T: UIView>(_: T?) -> Bool { false }
let inlinePillKey = NSAttributedString.Key("ExactInlinePill")
// A plan with a background on a run links `InlinePill.swift`, whose function takes precedence.
@MainActor @inline(__always) private func inlinePill<T: SessionView>(
  _: T, _: Snapshot, _: UInt32, in _: NSObject?
) -> NSObject? { nil }
@MainActor
func spokenByParagraph(_ host: SessionView, _ id: UInt32, _ automation: Bool) -> Bool {
  if truncatedControl(host.views[id]) { return true }
  guard let snapshot = host.snapshot, host.views[id] is UILabel,
    snapshot.role(id) == .text, !(automation && host.testIdentifier(id) != nil)
  else { return false }
  var parent = snapshot.parent(id)
  while let at = UInt32(exactly: parent), snapshot.node(at)?.kind == SceneKind.text.rawValue {
    let next = snapshot.parent(at)
    let role = snapshot.role(at)
    if (role != .none && role != .text) || snapshot.node(next)?.kind != SceneKind.text.rawValue {
      return host.views[at]?.isAccessibilityElement == true
    }
    parent = next
  }
  return false
}

// Read the committed scene. Sibling labels can still hold the preceding revision.
@MainActor
func inlineParagraph(
  _ host: SessionView, _ id: UInt32, _ label: UILabel?, _ height: CGFloat?,
  _ direction: NSWritingDirection, _ hyphenate: Bool, _ white: UInt32
) -> NSAttributedString? {
  guard let snapshot = host.snapshot else { return nil }
  let children = paragraphChildren(snapshot, id)
  guard !children.isEmpty else { return nil }
  func isLink(_ node: UInt32) -> Bool {
    #if HREFS
      return snapshot.row(node, .href) as ExactSceneHref? != nil
    #else
      return false
    #endif
  }
  func ink(_ child: UInt32, _ linked: Bool) -> UIColor {
    #if HREFS
      if linked {
        let run: ExactSceneTextColour? = snapshot.row(child, .textcolour)
        return run.map { host.packedControlColour($0.light, $0.dark) } ?? .link
      }
    #endif
    #if APPEARANCE
      return host.labelInk(snapshot.row(child, .textcolour))
    #else
      return .label
    #endif
  }
  let content = NSMutableAttributedString(string: "")
  var spoken: String?
  let ownerIsLink = isLink(id)
  var stack = children.reversed().map { ($0, true, ownerIsLink, UInt32?.none, NSObject?.none) }
  while let (child, include, parentIsLink, parentControl, parentPill) = stack.popLast() {
    guard let node = snapshot.node(child), !snapshot.displayNone(child) else { continue }
    let symbol = isRunSymbol(node)
    guard symbol || node.kind == SceneKind.text.rawValue else { continue }
    let linked = parentIsLink || isLink(child)
    let control = node.flags & SceneFlag.pressable != 0 ? child : parentControl
    let pill = label == nil ? nil : inlinePill(host, snapshot, child, in: parentPill)
    var speak = include
    if speak {
      var hidden = node.flags & SceneFlag.authoredInert != 0
      #if ACCESSIBILITY
        hidden = hidden || host.accessState(child) & SceneState.hidden != 0
      #endif
      if hidden || symbol
        || exact_snapshot_row(snapshot.raw, SceneTable.label.rawValue, UInt64(child)) != nil
      {
        // Copy the prefix only when the accessible text diverges from the visible runs.
        if spoken == nil { spoken = content.string }
        if !hidden { spoken?.append(snapshot.name(child)) }
        speak = false
      }
    }
    let nested = snapshot.children(child)
    if !nested.isEmpty {
      for run in nested.reversed() { stack.append((run, speak, linked, control, pill)) }
      continue
    }
    let text = symbol ? symbolText(child) : snapshot.text(child)
    if speak { spoken?.append(text) }
    if text.isEmpty { continue }
    guard let label else {
      content.mutableString.append(text)
      continue
    }
    // An image has no text style. Its sign takes that of the text around it, but no underline.
    let styled = symbol ? UInt32(exactly: snapshot.parent(child)) ?? child : child
    let run = host.textStyle(styled)
    let spacing = CGFloat(run?.spacing ?? 0)
    var attributes = lineAttributes(
      host.platformFont(styled), height, label.textAlignment, label.lineBreakMode,
      spacing, direction, hyphenate: hyphenate,
      tightening: label.allowsDefaultTighteningForTruncation)
    attributes.merge(textDecoration(symbol ? 0 : run?.decoration ?? 0)) { _, new in new }
    attributes[.foregroundColor] = ink(child, linked)
    if let pill { attributes[inlinePillKey] = pill }
    // Keep ownership through whitespace collapse, styled descendants and repeated words.
    if let control { attributes[inlineTarget] = NSNumber(value: control) }
    markLanguage(&attributes, snapshot, child)
    markRoom(&attributes, snapshot, child)
    markHover(&attributes, snapshot, child, in: id)
    markSymbol(&attributes, symbol ? child : nil)
    content.append(
      markdownText(
        host, child, text, label, height, direction, hyphenate, spacing, attributes)
        ?? NSAttributedString(string: text, attributes: attributes))
  }
  directAtoms(content)
  let final = paragraphText(content, white)
  if let owner = host.views[id], snapshot.role(id) != .none,
    exact_snapshot_row(snapshot.raw, SceneTable.label.rawValue, UInt64(id)) == nil
  {
    host.accessCustom.insert(id)
    let speech = spoken.map { NSAttributedString(string: $0) }
    owner.accessibilityLabel = speech.map { paragraphText($0, white).string } ?? final.string
  }
  hearHover(host, final, label)
  return placeRooms(final)
}

let inlineTarget = NSAttributedString.Key("ExactInlineTarget")

// A text with inline atoms links the concrete overload.
@inline(__always) private func directAtoms<T>(_: T) {}

// A paragraph with an element that hears the pointer links the concrete overloads.
@inline(__always) private func markHover<T>(_: inout T, _: Snapshot, _: UInt32, in _: UInt32) {}
@inline(__always) private func hearHover<T>(_: SessionView, _: T, _: UIView?) {}

// A paragraph with a symbol inside it links the concrete overloads.
@inline(__always) private func isRunSymbol<T>(_: T) -> Bool { false }
@inline(__always) private func markSymbol<T>(_: inout T, _: UInt32?) {}
@inline(__always) private func symbolText<T>(_: T) -> String { "" }

// An app with `lang` links the concrete overload.
@inline(__always) private func markLanguage<T>(_: inout T, _: Snapshot, _: UInt32) {}

// A paragraph with padding inside it links the concrete overloads.
@inline(__always) private func markRoom<T>(_: inout T, _: Snapshot, _: UInt32) {}
@inline(__always) private func placeRooms<T>(_ text: T) -> T { text }
