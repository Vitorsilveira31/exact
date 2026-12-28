import AppKit

// A text that the uniform renderer draws gets a view only for what asks for one: assistive
// technology that reads the window, a press that can start a selection, a list that keeps its
// reading position, or a command with that text (LLP 1172.023.007 D11).

/// The tables that say how a text looks and what it says. What offers details, actions or a language
/// to assistive technology is offered again with the views.
private let plainTables: UInt64 = [
  SceneTable.text, .label, .authored, .font, .site, .paint, .paintorder, .textcolour, .cliprect,
  .heading, .textstyle, .glyphlines, .lineargradient, .borderpattern,
].reduce(0) { $0 | 1 << $1.rawValue }

extension Snapshot {
  fileprivate func pathUp(_ id: UInt32) -> some Sequence<UInt32> {
    sequence(first: id) { UInt32(exactly: self.parent($0)) }
  }
}

@MainActor func macDrawsTextAlone(
  _ host: SessionView, _ scene: Snapshot, _ node: ExactSceneNode
) -> Bool {
  let id = node.node
  guard node.kind == SceneKind.text.rawValue, !host.textMounts.all,
    node.flags & ~(SceneFlag.layoutRtl | SceneFlag.authoredInert) == 0,
    hasGlyphLinesRow(scene, id), scene.firstChild(id) == nil,
    exact_snapshot_node_table_mask(scene.raw, id) & ~plainTables == 0,
    scene.row(id, .paragraphlinks) as ExactSceneParagraphLinks? == nil,
    !host.textMounts.nodes.contains(id)
  else { return false }
  // AppKit asks the window of a dialog or a sheet for its elements without asking the app's window.
  let modal = scene.entries.filter { $0.presentation != ScenePresentation.push.rawValue }
  return !scene.pathUp(id).contains { above in
    modal.contains { $0.node == above } || scene.row(above, .dialog) as ExactSceneDialog? != nil
  }
}

/// The view of an element, which a text without one gets now.
@MainActor func mountedMacView(_ host: SessionView, _ id: UInt32) -> NSView? {
  if let scene = host.snapshot, host.views[id] == nil, let node = scene.node(id),
    macDrawsTextAlone(host, scene, node)
  {
    host.mountTexts([id])
  }
  return host.views[id]
}

/// The view of a text that shows in a part of `clip`.
@MainActor func mountedMacText(
  _ host: SessionView, _ id: UInt32, in clip: NSView, _ port: CGRect
) -> NSView? {
  guard let scene = host.snapshot, let node = scene.node(id), macDrawsTextAlone(host, scene, node)
  else { return nil }
  let place = host.placement(id, in: scene)
  return place.parent.convert(place.frame, to: clip).intersects(port)
    ? mountedMacView(host, id) : nil
}

/// Gives views to the texts under a press. Those of a control leave the press to it.
@MainActor func mountMacTexts(_ host: SessionView, under event: NSEvent) {
  guard let scene = host.snapshot, !host.textMounts.all else { return }
  let under = scene.all.filter { id in
    guard host.views[id] == nil, let node = scene.node(id), macDrawsTextAlone(host, scene, node)
    else { return false }
    let place = host.placement(id, in: scene)
    let at = place.parent.convert(event.locationInWindow, from: nil)
    guard place.frame.contains(at), let window = place.parent.window, event.belongs(to: window),
      !place.parent.isHiddenOrHasHiddenAncestor
    else { return false }
    return !scene.pathUp(id).contains {
      (scene.node($0)?.flags ?? 0) & (SceneFlag.pressable | SceneFlag.disabled)
        == SceneFlag.pressable
    }
  }
  host.mountTexts(under)
}

/// Gives every text a view, from the first question of assistive technology on.
@MainActor func hearMacReader(_ host: SessionView?) {
  guard let host, let scene = host.snapshot, !host.textMounts.all else { return }
  let texts = scene.all.filter { id in
    host.views[id] == nil && scene.node(id).map { macDrawsTextAlone(host, scene, $0) } == true
  }
  host.mountTexts(texts)
  host.textMounts = MacTextMounts(all: true)
}

extension ExactWindow {
  override func accessibilityChildren() -> [Any]? {
    hearMacReader(sessionView)
    return super.accessibilityChildren()
  }

  override func accessibilityHitTest(_ point: NSPoint) -> Any? {
    hearMacReader(sessionView)
    return super.accessibilityHitTest(point)
  }
}

// An app can put the session in a window of its own.
extension SessionView {
  override func accessibilityChildren() -> [Any]? {
    hearMacReader(self)
    return super.accessibilityChildren()
  }

  override func accessibilityHitTest(_ point: NSPoint) -> Any? {
    hearMacReader(self)
    return super.accessibilityHitTest(point)
  }
}
